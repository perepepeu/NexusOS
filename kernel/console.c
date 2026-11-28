#include <stdint.h>
#include <console.h>
#include <io.h>
#include <utf8.h>

/* Fonte 5x7 propria: cada linha usa os cinco bits inferiores. */
static const uint8_t letters[26][7] = {
    {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30},
    {14,17,16,16,16,17,14}, {30,17,17,17,17,17,30},
    {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16},
    {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17},
    {14,4,4,4,4,4,14}, {7,2,2,2,18,18,12},
    {17,18,20,24,20,18,17}, {16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17}, {17,25,21,19,17,17,17},
    {14,17,17,17,17,17,14}, {30,17,17,30,16,16,16},
    {14,17,17,17,21,18,13}, {30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4},
    {17,17,17,17,17,17,14}, {17,17,17,17,17,10,4},
    {17,17,17,21,21,21,10}, {17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4}, {31,1,2,4,8,16,31},
};
static const uint8_t digits[10][7] = {
    {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14},
    {14,17,1,2,4,8,31}, {30,1,1,14,1,1,30},
    {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8},
    {14,17,17,14,17,17,14}, {14,17,17,15,1,1,14},
};

enum { MARGIN = 24, SCALE = 2, CELL_WIDTH = 12, CELL_HEIGHT = 18 };
static struct limine_framebuffer *screen;
static uint64_t cursor_x, cursor_y;
static uint32_t background, foreground;
static bool input_caret;
static uint64_t caret_x, caret_y;
static uint32_t caret_character;
static char pending_utf8[4];
static size_t pending_bytes;

static uint32_t channel(uint8_t value, uint8_t size, uint8_t shift) {
    return ((uint32_t)value * ((1u << size) - 1) / 255) << shift;
}

static uint32_t color(uint8_t red, uint8_t green, uint8_t blue) {
    return channel(red, screen->red_mask_size, screen->red_mask_shift)
        | channel(green, screen->green_mask_size, screen->green_mask_shift)
        | channel(blue, screen->blue_mask_size, screen->blue_mask_shift);
}

static void pixel(uint64_t x, uint64_t y, uint32_t value) {
    if (!screen || x >= screen->width || y >= screen->height) return;
    volatile uint32_t *row = (volatile uint32_t *)
        ((volatile uint8_t *)screen->address + y * screen->pitch);
    row[x] = value;
}

static void clear(void) {
    input_caret = false;
    pending_bytes=0;
    for (uint64_t y = 0; y < screen->height; ++y) {
        for (uint64_t x = 0; x < screen->width; ++x) {
            pixel(x, y, background);
        }
    }
    cursor_x = MARGIN;
    cursor_y = MARGIN;
}

static void console_clear_unlocked(void) {
    if (screen) clear();
}

static bool valid_channel(uint8_t size, uint8_t shift) {
    return size > 0 && size <= 8 && shift + size <= 32;
}

static bool console_init_unlocked(struct limine_framebuffer_response *response) {
    screen = 0;
    if (!response || !response->framebuffers) {
        return false;
    }
    for (uint64_t i = 0; i < response->framebuffer_count; ++i) {
        struct limine_framebuffer *fb = response->framebuffers[i];
        if (!fb || !fb->address || ((uintptr_t)fb->address & 3) || fb->memory_model != LIMINE_FRAMEBUFFER_RGB
                || fb->bpp != 32 || fb->pitch % 4 != 0
                || fb->width > UINT64_MAX / 4 || fb->pitch < fb->width * 4
                || fb->height == 0 || fb->pitch > UINT64_MAX / fb->height
                || (uintptr_t)fb->address > UINTPTR_MAX - fb->pitch * fb->height
                || fb->width < 2 * MARGIN + CELL_WIDTH
                || fb->height < 2 * MARGIN + CELL_HEIGHT
                || !valid_channel(fb->red_mask_size, fb->red_mask_shift)
                || !valid_channel(fb->green_mask_size, fb->green_mask_shift)
                || !valid_channel(fb->blue_mask_size, fb->blue_mask_shift)) {
            continue;
        }
        uint32_t red = ((1u << fb->red_mask_size) - 1) << fb->red_mask_shift;
        uint32_t green = ((1u << fb->green_mask_size) - 1) << fb->green_mask_shift;
        uint32_t blue = ((1u << fb->blue_mask_size) - 1) << fb->blue_mask_shift;
        if ((red & green) || (red & blue) || (green & blue)) continue;
        screen = fb;
        background = color(16, 24, 32);
        foreground = color(220, 235, 245);
        clear();
        return true;
    }
    return false;
}

static uint8_t ascii_row(uint32_t c, unsigned int row) {
    if(row>=7) return 0;
    if(c>='a' && c<='z') {
        static const uint8_t lower[26][7]={
            {0,0,14,1,15,17,15},{16,16,22,25,17,17,30},{0,0,14,16,16,17,14},
            {1,1,13,19,17,17,15},{0,0,14,17,31,16,14},{6,9,8,28,8,8,8},
            {0,15,17,17,15,1,14},{16,16,22,25,17,17,17},{4,0,12,4,4,4,14},
            {2,0,6,2,2,18,12},{16,16,18,20,24,20,18},{12,4,4,4,4,4,14},
            {0,0,26,21,21,21,21},{0,0,22,25,17,17,17},{0,0,14,17,17,17,14},
            {0,0,30,17,30,16,16},{0,0,15,17,15,1,1},{0,0,22,25,16,16,16},
            {0,0,15,16,14,1,30},{8,8,28,8,8,9,6},{0,0,17,17,17,19,13},
            {0,0,17,17,17,10,4},{0,0,17,17,21,21,10},{0,0,17,10,4,10,17},
            {0,0,17,17,15,1,14},{0,0,31,2,4,8,31},
        }; return lower[c-'a'][row];
    }
    if (c >= 'A' && c <= 'Z') return letters[c - 'A'][row];
    if (c >= '0' && c <= '9') return digits[c - '0'][row];
    switch (c) {
        case ' ': return 0;
        case '.': return row == 6 ? 4 : 0;
        case ':': return row == 2 || row == 5 ? 4 : 0;
        case '-': return row == 3 ? 14 : 0;
        case '_': return row == 6 ? 31 : 0;
        case '/': return (uint8_t)(1u << (row * 4 / 6));
        case ';': return row == 2 || row == 5 ? 4 : row == 6 ? 8 : 0;
        case '[': return row == 0 || row == 6 ? 14 : 8;
        case ']': return row == 0 || row == 6 ? 14 : 2;
        case '(': return row == 0 || row == 6 ? 2 : row == 1 || row == 5 ? 4 : 8;
        case ')': return row == 0 || row == 6 ? 8 : row == 1 || row == 5 ? 4 : 2;
        case '=': return row == 2 || row == 4 ? 31 : 0;
        case '%': return row == 0 || row == 1 ? 25 : row == 5 || row == 6 ? 19 : (uint8_t)(1u << (row - 1));
        case '>': return row < 4 ? (uint8_t)(1u << (4 - row)) : (uint8_t)(1u << (row - 2));
        case '<': return row < 4 ? (uint8_t)(1u << row) : (uint8_t)(1u << (6 - row));
        case '!': return row < 4 || row == 6 ? 4 : 0;
        case '?': { static const uint8_t question[7] = {14,17,1,2,4,0,4}; return question[row]; }
        case ',': return row == 5 ? 4 : row == 6 ? 8 : 0;
        case '\'': return row < 2 ? 4 : 0;
        case '"': return row < 2 ? 10 : 0;
        case '`': return row == 0 ? 8 : row == 1 ? 4 : 0;
        case '\\': return (uint8_t)(1u << (4 - row * 4 / 6));
        case '|': return 4;
        case '+': return row == 3 ? 31 : row > 0 && row < 6 ? 4 : 0;
        case '#': return row == 2 || row == 4 ? 31 : 10;
        case '^': return row == 0 ? 4 : row == 1 ? 10 : 0;
        case '~': return row == 2 ? 9 : row == 3 ? 22 : 0;
        case '*': return row == 2 || row == 4 ? 10 : row == 3 ? 4 : 0;
        case '{': return row == 0 || row == 6 ? 6 : row == 3 ? 8 : 4;
        case '}': return row == 0 || row == 6 ? 12 : row == 3 ? 2 : 4;
        case '$': { static const uint8_t dollar[7] = {4,15,20,14,5,30,4}; return dollar[row]; }
        case '@': { static const uint8_t at[7] = {14,17,23,21,23,16,14}; return at[row]; }
        case '&': { static const uint8_t amp[7] = {12,18,20,8,21,18,13}; return amp[row]; }
        default: {
            static const uint8_t unknown[7] = {14,17,1,2,4,0,4};
            return unknown[row];
        }
    }
}

static uint8_t glyph_row(uint32_t c,unsigned int row) {
    if(c<128) return ascii_row(c,row);
    if(c==0xe7 || c==0xc7) return row<7 ? ascii_row(c==0xe7 ? 'c':'C',row):row==7 ? 4:8;
    uint32_t base=0,accent=0;
    static const struct { uint32_t first; const char *bases; const char *marks; } forms[]={
        {0xc0,"AAAAAA","`'^~\"o"},{0xc8,"EEEE","`'^\""},{0xcc,"IIII","`'^\""},
        {0xd1,"N","~"},{0xd2,"OOOOO","`'^~\""},{0xd9,"UUUU","`'^\""},{0xdd,"Y","'"},
        {0xe0,"aaaaaa","`'^~\"o"},{0xe8,"eeee","`'^\""},{0xec,"iiii","`'^\""},
        {0xf1,"n","~"},{0xf2,"ooooo","`'^~\""},{0xf9,"uuuu","`'^\""},{0xfd,"y","'"},
        {0xff,"y","\""},{0x178,"Y","\""},
    };
    for(unsigned int i=0;i<sizeof forms/sizeof *forms;++i)
        for(unsigned int j=0;forms[i].bases[j];++j) if(c==forms[i].first+j) { base=(unsigned char)forms[i].bases[j]; accent=(unsigned char)forms[i].marks[j]; }
    if(base) {
        if(row>=2) return ascii_row(base,row-2);
        if(accent=='\'') return row ? 4:2;
        if(accent=='`') return row ? 4:8;
        if(accent=='^') return row ? 10:4;
        if(accent=='~') return row ? 22:9;
        if(accent=='"') return row ? 0:10;
        return row ? 10:4;
    }
    if(c==0xb4) return row==0 ? 2:row==1 ? 4:0;
    if(c==0xa8) return row==0 ? 10:0;
    if(c==0xaa || c==0xba) return row<5 ? ascii_row(c==0xaa ? 'a':'o',row+2):row==6 ? 14:0;
    if(c==0xb0) return row==0 || row==2 ? 6:row==1 ? 9:0;
    if(c==0xb9) return row<4 ? 4:0;
    if(c==0xb2 || c==0xb3) { static const uint8_t super[2][5]={{14,1,6,8,15},{14,1,6,1,14}}; return row<5 ? super[c-0xb2][row]:0; }
    if(c==0xac) return row==3 ? 31:row==4 || row==5 ? 1:0;
    if(c==0xa0) return 0;
    if(c==0xa3) { static const uint8_t pound[7]={6,9,8,28,8,8,31}; return row<7 ? pound[row]:0; }
    if(c==0xa2) return row<7 ? ascii_row('c',row)|(row>1 ? 4:0):0;
    if(c==0xa7) { static const uint8_t section[9]={14,16,12,18,9,6,1,14,0}; return section[row]; }
    if(c==0x20ac) { static const uint8_t euro[7]={7,8,30,8,30,8,7}; return row<7 ? euro[row]:0; }
    /* Valid Unicode without a bitmap has one visible replacement cell. */
    return row==0 || row==8 ? 31:17;
}

static void newline(void) {
    cursor_x = MARGIN;
    cursor_y += CELL_HEIGHT;
    uint64_t bottom = MARGIN + ((screen->height - 2 * MARGIN) / CELL_HEIGHT) * CELL_HEIGHT;
    if (cursor_y + CELL_HEIGHT > bottom) {
        for (uint64_t y = MARGIN; y < bottom; ++y) {
            for (uint64_t x = MARGIN; x < screen->width - MARGIN; ++x) {
                uint32_t value = background;
                if (y + CELL_HEIGHT < bottom) {
                    volatile uint32_t *row = (volatile uint32_t *)
                        ((volatile uint8_t *)screen->address + (y + CELL_HEIGHT) * screen->pitch);
                    value = row[x];
                }
                pixel(x, y, value);
            }
        }
        cursor_y -= CELL_HEIGHT;
    }
}

static void cell(uint64_t x_position, uint64_t y_position, uint32_t c) {
    for (unsigned int y = 0; y < CELL_HEIGHT; ++y) {
        uint8_t bits = glyph_row(c, y / SCALE);
        for (unsigned int x = 0; x < CELL_WIDTH; ++x) {
            bool set = x < 5 * SCALE && (bits & (1u << (4 - x / SCALE)));
            pixel(x_position + x, y_position + y, set ? foreground : background);
        }
    }
}

static void console_input_unlocked(const char *prompt, const char *line, unsigned int cursor) {
    if (!screen) return;
    uint64_t columns = (screen->width - 2 * MARGIN) / CELL_WIDTH;
    size_t prompt_bytes=0,line_bytes=0;
    while(prompt[prompt_bytes]) ++prompt_bytes;
    while(line[line_bytes]) ++line_bytes;
    uint64_t prefix=utf8_columns(prompt,prompt_bytes),length=utf8_columns(line,line_bytes);
    /* Keep room to edit even when cwd is longer than the screen. */
    uint64_t maximum_prefix=columns/2, skip=0;
    if(prefix>maximum_prefix) { skip=prefix-maximum_prefix; prefix=maximum_prefix; }
    if(cursor>line_bytes) cursor=(unsigned int)line_bytes;
    uint64_t caret_column=utf8_columns(line,cursor);
    uint64_t available = columns - prefix - 1;
    uint64_t offset = available && caret_column >= available ? caret_column - available + 1 : 0;
    for (uint64_t i = 0; i < columns; ++i) cell(MARGIN + i * CELL_WIDTH, cursor_y, ' ');
    size_t at=0; for(uint64_t i=0;i<skip;++i) at=utf8_next(prompt,prompt_bytes,at);
    for(uint64_t i=0;i<prefix;++i) {
        uint32_t c=0xfffd; (void)utf8_decode(prompt+at,prompt_bytes-at,&c);
        cell(MARGIN+i*CELL_WIDTH,cursor_y,skip && i<3 ? '.':c); at=utf8_next(prompt,prompt_bytes,at);
    }
    at=0; for(uint64_t i=0;i<offset;++i) at=utf8_next(line,line_bytes,at);
    for(uint64_t i=0;i<available && offset+i<length;++i) {
        uint32_t c=0xfffd; (void)utf8_decode(line+at,line_bytes-at,&c);
        cell(MARGIN+(prefix+i)*CELL_WIDTH,cursor_y,c); at=utf8_next(line,line_bytes,at);
    }
    uint64_t caret = prefix + (available ? caret_column - offset : 0);
    caret_x = MARGIN + caret * CELL_WIDTH;
    caret_y = cursor_y;
    caret_character=' ';
    if(available && cursor<line_bytes) { caret_character=0xfffd; (void)utf8_decode(line+cursor,line_bytes-cursor,&caret_character); }
    input_caret = true;
    for (unsigned int y = 15; y < 17; ++y)
        for (unsigned int x = 0; x < 5 * SCALE; ++x)
            pixel(MARGIN + caret * CELL_WIDTH + x, cursor_y + y, foreground);
    cursor_x = MARGIN + caret * CELL_WIDTH;
}

static void write_scalar(uint32_t c) {
    if (input_caret) {
        cell(caret_x, caret_y, caret_character);
        input_caret = false;
    }
        if (!c) return; /* NUL e um byte transferido, sem glifo no framebuffer. */
        if (c == '\n') { newline(); return; }
        if (c == '\r') { cursor_x = MARGIN; return; }
        if(c=='\t') { for(unsigned int i=0;i<4;++i) write_scalar(' '); return; }
        if (c == '\b') {
            if (cursor_x > MARGIN) cursor_x -= CELL_WIDTH;
            else if (cursor_y > MARGIN) {
                cursor_y -= CELL_HEIGHT;
                cursor_x = MARGIN + ((screen->width - 2 * MARGIN) / CELL_WIDTH - 1) * CELL_WIDTH;
            } else return;
            for (unsigned int y = 0; y < CELL_HEIGHT; ++y)
                for (unsigned int x = 0; x < CELL_WIDTH; ++x)
                    pixel(cursor_x + x, cursor_y + y, background);
            return;
        }
        if (cursor_x + CELL_WIDTH > screen->width - MARGIN) newline();
        cell(cursor_x, cursor_y, c);
        cursor_x += CELL_WIDTH;
}
static void console_write_n_unlocked(const char *text, size_t bytes) {
    if(!screen) return;
    while(bytes--) {
        pending_utf8[pending_bytes++]=*text++;
        while(pending_bytes) {
            uint32_t c; size_t consumed=utf8_decode(pending_utf8,pending_bytes,&c);
            if(!consumed) break;
            write_scalar(c); pending_bytes-=consumed;
            for(size_t i=0;i<pending_bytes;++i) pending_utf8[i]=pending_utf8[i+consumed];
        }
    }
}
bool console_init(struct limine_framebuffer_response *response) {
    uint64_t flags = irq_save(); bool ok = console_init_unlocked(response); irq_restore(flags); return ok;
}
bool console_info(struct console_info *out) {
    uint64_t flags = irq_save(); bool ok = screen && out;
    if (ok) *out = (struct console_info){screen->width,screen->height,screen->pitch,screen->bpp,
        screen->red_mask_size,screen->red_mask_shift,screen->green_mask_size,screen->green_mask_shift,
        screen->blue_mask_size,screen->blue_mask_shift};
    irq_restore(flags); return ok;
}
void console_clear(void) {
    uint64_t flags = irq_save(); console_clear_unlocked(); irq_restore(flags);
}
void console_input(const char *prompt, const char *line, unsigned int cursor) {
    uint64_t flags = irq_save(); console_input_unlocked(prompt, line, cursor); irq_restore(flags);
}
void console_write(const char *text) {
    size_t bytes = 0; while (text[bytes]) ++bytes;
    console_write_n(text, bytes);
}
void console_write_n(const char *text, size_t bytes) {
    uint64_t flags = irq_save(); console_write_n_unlocked(text, bytes); irq_restore(flags);
}
