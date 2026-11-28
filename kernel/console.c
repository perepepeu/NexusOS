#include <stdint.h>
#include <console.h>
#include <io.h>
#include <utf8.h>
#include <font.h>

enum { MARGIN = 24, CELL_WIDTH = FONT_WIDTH, CELL_HEIGHT = FONT_HEIGHT };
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
    const uint8_t *bitmap=font_bitmap(c);
    for (unsigned int y = 0; y < CELL_HEIGHT; ++y) {
        uint8_t bits = bitmap[y];
        for (unsigned int x = 0; x < CELL_WIDTH; ++x) {
            bool set = bits & (0x80u >> x);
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
    for (unsigned int y = CELL_HEIGHT-2; y < CELL_HEIGHT; ++y)
        for (unsigned int x = 0; x < CELL_WIDTH; ++x)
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
size_t console_columns(void) {
    uint64_t flags=irq_save(); size_t columns=screen ? (screen->width-2*MARGIN)/CELL_WIDTH:80;
    irq_restore(flags); return columns;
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
