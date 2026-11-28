#include <console.h>
#include <io.h>
#include <utf8.h>
#include <grapheme.h>
#include <terminal_view.h>
#include <runtime.h>
enum { MARGIN=24,HISTORY_EVENTS=32768,CLUSTER_BYTES=HISTORY_EVENTS*4,INPUT_BYTES=512 };
static struct limine_framebuffer *screen;
static struct text_surface surface;
static const struct bitmap_font *active_font;
static struct text_style style={0xdcebf5,0x101820,1,0,0};
static uint32_t events[HISTORY_EVENTS];
static size_t head,count,scroll_offset,cell_width=8,cell_height=16,columns=80,rows=25;
struct cursor { size_t row,col,last_row,last_col,maximum;struct grapheme_state grapheme; };
static struct cursor output;
static char live_cluster[CLUSTER_BYTES],replay_cluster[CLUSTER_BYTES];
static size_t live_bytes;
static char pending[4];static size_t pending_bytes;
static bool input_wanted,input_visible;
static char input_prompt[INPUT_BYTES],input_line[INPUT_BYTES];static size_t input_cursor;
static void (*input_poll)(void);
static void poll_input(void) { if(input_poll)input_poll(); }
/* IRQs remain masked to protect the console, but the small PS/2 hardware FIFO
 * must be drained while bulk drawing/copying. The hook never renders or yields. */
static void fill_area(size_t x,size_t y,size_t width,size_t height,uint32_t color) {
    while(height){size_t part=height>8 ? 8:height;renderer_fill(&surface,x,y,width,part,color);poll_input();y+=part;height-=part;}
}
static uint32_t event_at(size_t n) { return events[(head+n)%HISTORY_EVENTS]; }
static size_t live_top(const struct cursor *c) { return c->maximum+1>rows ? c->maximum+1-rows:0; }
/* 1=new text cell, 2=cluster extension, 3=erase, 0=control. */
static unsigned int position(struct cursor *c,uint32_t scalar) {
    if(scalar=='\n') { ++c->row;c->col=0;c->grapheme=(struct grapheme_state){0}; }
    else if(scalar=='\r') { c->col=0;c->grapheme=(struct grapheme_state){0}; }
    else if(scalar=='\b') {
        if(c->col)--c->col;else if(c->row){--c->row;c->col=columns-1;}
        c->last_row=c->row;c->last_col=c->col;c->grapheme=(struct grapheme_state){0};return 3;
    } else {
        if(!grapheme_feed(&c->grapheme,scalar))return 2;
        if(c->col>=columns){++c->row;c->col=0;}
        c->last_row=c->row;c->last_col=c->col;++c->col;
        if(c->row>c->maximum)c->maximum=c->row;
        return 1;
    }
    if(c->row>c->maximum)c->maximum=c->row;
    return 0;
}
static void cluster_at(size_t row,size_t col,size_t top,const char *text,size_t bytes) {
    if(row>=top && row-top<rows)renderer_cluster(&surface,active_font,&style,MARGIN+col*cell_width,MARGIN+(row-top)*cell_height,text,bytes);
}
static void erase_at(size_t row,size_t col,size_t top) {
    if(row>=top && row-top<rows)fill_area(MARGIN+col*cell_width,MARGIN+(row-top)*cell_height,cell_width,cell_height,style.background);
}
static void draw_input(void) {
    if(!screen || !input_wanted || scroll_offset)return;
    size_t y=MARGIN+(output.row-live_top(&output))*cell_height;
    fill_area(MARGIN,y,columns*cell_width,cell_height,style.background);
    size_t pbytes=strlen(input_prompt),lbytes=strlen(input_line),prefix=grapheme_columns(input_prompt,pbytes),skip=0;
    if(prefix>columns/2){skip=prefix-columns/2;prefix=columns/2;}
    size_t at=0;for(size_t i=0;i<skip;++i)at=grapheme_next(input_prompt,pbytes,at);
    for(size_t i=0;i<prefix;++i) {
        size_t end=grapheme_next(input_prompt,pbytes,at);
        renderer_cluster(&surface,active_font,&style,MARGIN+i*cell_width,y,skip && i<3 ? ".":input_prompt+at,skip && i<3 ? 1:end-at);at=end;
    }
    struct terminal_window view=terminal_line_window(input_line,input_cursor,columns,prefix);
    at=view.start;
    for(size_t i=0;at<view.end;++i){size_t end=grapheme_next(input_line,lbytes,at);renderer_cluster(&surface,active_font,&style,MARGIN+(prefix+i)*cell_width,y,input_line+at,end-at);at=end;}
    fill_area(MARGIN+view.caret_column*cell_width,y+cell_height-2,cell_width,2,style.foreground);input_visible=true;
}
static void repaint(void) {
    if(!screen)return;
    struct cursor final={0};for(size_t i=0;i<count;++i){(void)position(&final,event_at(i));if(!(i&63))poll_input();}
    size_t maximum=live_top(&final);if(scroll_offset>maximum)scroll_offset=maximum;
    size_t top=maximum-scroll_offset;
    fill_area(0,0,surface.width,surface.height,style.background);
    struct cursor c={0};size_t used=0,cluster_row=0,cluster_col=0;
    for(size_t i=0;i<count;++i) {
        if(!(i&31))poll_input();
        uint32_t cp=event_at(i);unsigned int action=position(&c,cp);
        if(action!=2 && used){cluster_at(cluster_row,cluster_col,top,replay_cluster,used);used=0;}
        if(action==1){cluster_row=c.last_row;cluster_col=c.last_col;}
        if(action==1 || action==2){char encoded[4];size_t n=utf8_encode(cp,encoded);if(n<=sizeof replay_cluster-used){memcpy(replay_cluster+used,encoded,n);used+=n;}}
        if(action==3)erase_at(c.last_row,c.last_col,top);
    }
    if(used)cluster_at(cluster_row,cluster_col,top,replay_cluster,used);
    output=final;live_bytes=used;if(used)memcpy(live_cluster,replay_cluster,used);
    input_visible=false;draw_input();
}
static void scroll_pixels(size_t distance) {
    if(distance>=rows){fill_area(MARGIN,MARGIN,columns*cell_width,rows*cell_height,style.background);return;}
    size_t pixels=distance*cell_height,bottom=MARGIN+rows*cell_height;
    for(size_t y=MARGIN;y+pixels<bottom;++y){memmove(surface.pixels+y*surface.pitch+MARGIN*4,surface.pixels+(y+pixels)*surface.pitch+MARGIN*4,columns*cell_width*4);if(!(y&7))poll_input();}
    fill_area(MARGIN,bottom-pixels,columns*cell_width,pixels,style.background);
}
static void scalar(uint32_t cp) {
    if(!cp)return;
    if(cp=='\t'){for(unsigned int i=0;i<4;++i)scalar(' ');return;}
    bool evicted=false;
    if(count==HISTORY_EVENTS) {
        do {uint32_t old=events[head];head=(head+1)%HISTORY_EVENTS;--count;if(old=='\n')break;}while(count);
        evicted=true;
    }
    events[(head+count++)%HISTORY_EVENTS]=cp;
    if(evicted){repaint();return;}
    size_t old_top=live_top(&output);
    if(input_visible){fill_area(MARGIN,MARGIN+(output.row-old_top)*cell_height,columns*cell_width,cell_height,style.background);input_visible=false;}
    unsigned int action=position(&output,cp);size_t new_top=live_top(&output);
    if(scroll_offset){scroll_offset+=new_top-old_top;return;}
    if(new_top>old_top)scroll_pixels(new_top-old_top);
    if(action==1)live_bytes=0;
    if(action==1 || action==2){char text[4];size_t n=utf8_encode(cp,text);if(n>sizeof live_cluster-live_bytes)live_bytes=0;memcpy(live_cluster+live_bytes,text,n);live_bytes+=n;cluster_at(output.last_row,output.last_col,new_top,live_cluster,live_bytes);}
    else {live_bytes=0;if(action==3)erase_at(output.last_row,output.last_col,new_top);}
}
static void write_bytes(const char *text,size_t bytes) {
    if(!screen)return;
    while(bytes--) {
        pending[pending_bytes++]=*text++;
        while(pending_bytes) {
            uint32_t cp;size_t n=utf8_decode(pending,pending_bytes,&cp);if(!n)break;
            scalar(cp);pending_bytes-=n;for(size_t i=0;i<pending_bytes;++i)pending[i]=pending[i+n];
        }
    }
    if(!output.col)draw_input();
}
bool console_init(struct limine_framebuffer_response *response) {
    uint64_t flags=irq_save();screen=0;input_poll=0;active_font=font_builtin();style=(struct text_style){0xdcebf5,0x101820,1,0,0};
    cell_width=8;cell_height=16;columns=80;rows=25;
    head=count=scroll_offset=live_bytes=pending_bytes=0;output=(struct cursor){0};input_wanted=input_visible=false;
    if(response && response->framebuffers)for(uint64_t i=0;i<response->framebuffer_count;++i) {
        struct limine_framebuffer *fb=response->framebuffers[i];
        if(!fb || !fb->address || (uintptr_t)fb->address%4 || fb->memory_model!=LIMINE_FRAMEBUFFER_RGB || fb->bpp!=32 || !fb->pitch || fb->pitch%4 || fb->height>SIZE_MAX/fb->pitch || (uintptr_t)fb->address>UINTPTR_MAX-fb->pitch*fb->height)continue;
        struct text_surface s={(uint8_t *)fb->address,fb->pitch*fb->height,fb->width,fb->height,fb->pitch,fb->red_mask_size,fb->red_mask_shift,fb->green_mask_size,fb->green_mask_shift,fb->blue_mask_size,fb->blue_mask_shift};
        if(fb->width<2*MARGIN+cell_width || fb->height<2*MARGIN+cell_height || !renderer_surface_valid(&s))continue;
        screen=fb;surface=s;columns=(fb->width-2*MARGIN)/cell_width;rows=(fb->height-2*MARGIN)/cell_height;repaint();break;
    }
    bool ok=screen!=0;irq_restore(flags);return ok;
}
bool console_info(struct console_info *out) {
    uint64_t flags=irq_save();bool ok=screen && out;
    if(ok)*out=(struct console_info){screen->width,screen->height,screen->pitch,screen->bpp,screen->red_mask_size,screen->red_mask_shift,screen->green_mask_size,screen->green_mask_shift,screen->blue_mask_size,screen->blue_mask_shift};
    irq_restore(flags);return ok;
}
void console_clear(void) {
    uint64_t flags=irq_save();head=count=scroll_offset=live_bytes=pending_bytes=0;output=(struct cursor){0};input_wanted=input_visible=false;repaint();irq_restore(flags);
}
size_t console_columns(void) { return screen ? columns:80; }
void console_set_input_poll(void (*hook)(void)) { uint64_t flags=irq_save();input_poll=hook;irq_restore(flags); }
static void copy_input(char *out,const char *text) {
    size_t n=strlen(text);if(n>=INPUT_BYTES){n=INPUT_BYTES-1;while(n && ((unsigned char)text[n]&0xc0)==0x80)--n;}memcpy(out,text,n);out[n]=0;
}
void console_input(const char *prompt,const char *line,unsigned int cursor) {
    uint64_t flags=irq_save();
    if(screen){copy_input(input_prompt,prompt);copy_input(input_line,line);input_cursor=cursor;input_wanted=true;if(output.col)scalar('\n');draw_input();}
    irq_restore(flags);
}
void console_commit_input(const char *prompt,const char *line) {
    uint64_t flags=irq_save();input_wanted=false;input_visible=false;
    if(screen){fill_area(MARGIN,MARGIN+(output.row-live_top(&output))*cell_height,columns*cell_width,cell_height,style.background);write_bytes(prompt,strlen(prompt));write_bytes(line,strlen(line));}
    irq_restore(flags);
}
void console_write(const char *text) { console_write_n(text,strlen(text)); }
void console_write_n(const char *text,size_t bytes) { uint64_t flags=irq_save();write_bytes(text,bytes);irq_restore(flags); }
const struct bitmap_font *console_font(void) { return active_font ? active_font:font_builtin(); }
struct text_style console_style(void) { return style; }
bool console_configure(const struct bitmap_font *font,const struct text_style *selected) {
    size_t w=renderer_cell_width(font,selected),h=renderer_cell_height(font,selected);
    if(!w || !h || selected->foreground>0xffffff || selected->background>0xffffff || selected->foreground==selected->background || (screen && (w>screen->width-2*MARGIN || h>screen->height-2*MARGIN)))return false;
    uint64_t flags=irq_save();active_font=font;style=*selected;cell_width=w;cell_height=h;if(screen){columns=(screen->width-2*MARGIN)/w;rows=(screen->height-2*MARGIN)/h;}repaint();irq_restore(flags);return true;
}
void console_scrollback(int lines) {
    uint64_t flags=irq_save();size_t maximum=live_top(&output);
    if(lines>0){size_t add=(unsigned int)lines;scroll_offset=add>maximum-scroll_offset ? maximum:scroll_offset+add;}
    else {size_t sub=0-(uint64_t)(int64_t)lines;scroll_offset=sub>scroll_offset ? 0:scroll_offset-sub;}
    repaint();irq_restore(flags);
}
void console_scrollback_end(void) { uint64_t flags=irq_save();if(scroll_offset){scroll_offset=0;repaint();}irq_restore(flags); }
size_t console_scrollback_offset(void) { return scroll_offset; }
size_t console_scrollback_copy(char *out,size_t capacity) {
    if(!out || !capacity)return 0;
    uint64_t flags=irq_save();size_t used=0,top=live_top(&output)-scroll_offset;struct cursor c={0};
    for(size_t i=0;i<count;++i){uint32_t cp=event_at(i);(void)position(&c,cp);if(c.row<top || c.row>=top+rows)continue;char encoded[4];size_t n=utf8_encode(cp,encoded);if(n>=capacity-used)break;memcpy(out+used,encoded,n);used+=n;}
    out[used]=0;irq_restore(flags);return used;
}
