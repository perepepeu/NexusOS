#include <renderer.h>
#include <grapheme.h>
#include <utf8.h>
static bool channel_valid(uint8_t bits,uint8_t shift) { return bits && bits<=8 && shift+bits<=32; }
bool renderer_surface_valid(const struct text_surface *s) {
    if(!s || !s->pixels || !s->width || !s->height || s->width>SIZE_MAX/4 || s->pitch<s->width*4 || s->height>SIZE_MAX/s->pitch || s->bytes<s->height*s->pitch) return false;
    if(!channel_valid(s->rm,s->rs) || !channel_valid(s->gm,s->gs) || !channel_valid(s->bm,s->bs))return false;
    uint32_t r=((1u<<s->rm)-1)<<s->rs,g=((1u<<s->gm)-1)<<s->gs,b=((1u<<s->bm)-1)<<s->bs;
    return !(r&g) && !(r&b) && !(g&b);
}
static bool style_valid(const struct text_style *s) { return s && s->scale>=1 && s->scale<=4 && s->hspace<=16 && s->vspace<=16; }
size_t renderer_cell_width(const struct bitmap_font *f,const struct text_style *s) { return f && style_valid(s) ? f->width*s->scale+s->hspace:0; }
size_t renderer_cell_height(const struct bitmap_font *f,const struct text_style *s) { return f && style_valid(s) ? f->height*s->scale+s->vspace:0; }
static uint32_t pixel_color(const struct text_surface *s,uint32_t rgb) {
    return (((rgb>>16)&255)*((1u<<s->rm)-1)/255)<<s->rs | (((rgb>>8)&255)*((1u<<s->gm)-1)/255)<<s->gs | ((rgb&255)*((1u<<s->bm)-1)/255)<<s->bs;
}
static void pixel(const struct text_surface *s,size_t x,size_t y,uint32_t value) {
    if(x>=s->width || y>=s->height)return;
    uint8_t *p=s->pixels+y*s->pitch+x*4;p[0]=(uint8_t)value;p[1]=(uint8_t)(value>>8);p[2]=(uint8_t)(value>>16);p[3]=(uint8_t)(value>>24);
}
void renderer_fill(const struct text_surface *s,size_t x,size_t y,size_t w,size_t h,uint32_t rgb) {
    if(!renderer_surface_valid(s) || x>=s->width || y>=s->height)return;
    if(w>s->width-x)w=s->width-x;
    if(h>s->height-y)h=s->height-y;
    uint32_t color=pixel_color(s,rgb);
    for(size_t row=0;row<h;++row)for(size_t col=0;col<w;++col)pixel(s,x+col,y+row,color);
}
static void bitmap(const struct text_surface *s,const struct glyph_bitmap *g,const struct text_style *style,size_t x,size_t y,bool mark) {
    uint32_t color=pixel_color(s,style->foreground);
    for(unsigned int row=0;row<g->height;++row)for(unsigned int col=0;col<g->width;++col) {
        bool set=g->present ? !!(g->bytes[row*g->stride+col/8]&(0x80u>>(col%8))):
            mark ? (row<3 && col<3 && row==col):(row==1 || row+2==g->height || col==1 || col+2==g->width);
        if(set)for(unsigned int dy=0;dy<style->scale;++dy)for(unsigned int dx=0;dx<style->scale;++dx)
            if(x<=SIZE_MAX-col*style->scale-dx && y<=SIZE_MAX-row*style->scale-dy)pixel(s,x+col*style->scale+dx,y+row*style->scale+dy,color);
    }
}
void renderer_cluster_glyphs(const struct bitmap_font *font,const char *text,size_t bytes,renderer_glyph_sink sink,void *context) {
    if(!font || !text || !bytes || !sink)return;
    struct glyph_bitmap sequence=font_sequence(font,text,bytes);
    if(sequence.present){sink(context,&sequence,false);return;}
    uint32_t base=0xfffd;size_t first=utf8_decode(text,bytes,&base);if(!first)first=1;
    bool leading=unicode_mark(base);if(leading)base=0x25cc;
    uint32_t composed=base;unsigned int last=0;
    for(size_t at=leading ? 0:first;at<bytes;) {
        uint32_t c=0xfffd;size_t n=utf8_decode(text+at,bytes-at,&c);if(!n)n=1;
        unsigned int cc=unicode_combining_class(c);uint32_t combined=unicode_compose(composed,c);
        if(combined && (last<cc || !last))composed=combined;else last=cc;
        at+=n;
    }
    struct glyph_bitmap g=font_get(font,composed);bool use_composed=g.present;
    if(!use_composed)g=font_get(font,base);
    sink(context,&g,false);
    uint32_t current=base;last=0;
    for(size_t at=leading ? 0:first;at<bytes;) {
        uint32_t c=0xfffd;size_t n=utf8_decode(text+at,bytes-at,&c);if(!n)n=1;
        unsigned int cc=unicode_combining_class(c);uint32_t combined=unicode_compose(current,c);
        if(use_composed && combined && (last<cc || !last))current=combined;
        else {
            last=cc;
            if(c!=0x200c && c!=0x200d && !(c>=0xfe00 && c<=0xfe0f) && !(c>=0xe0100 && c<=0xe01ef)) {
                g=font_get(font,c);sink(context,&g,true);
            }
        }
        at+=n;
    }
}
struct legacy_sink { const struct text_surface *surface;const struct text_style *style;size_t x,y; };
static void legacy_glyph(void *context,const struct glyph_bitmap *g,bool mark) {
    struct legacy_sink *c=context;bitmap(c->surface,g,c->style,c->x,c->y,mark);
}
void renderer_cluster(const struct text_surface *s,const struct bitmap_font *font,const struct text_style *style,size_t x,size_t y,const char *text,size_t bytes) {
    if(!renderer_surface_valid(s) || !font || !style_valid(style) || x>=s->width || y>=s->height)return;
    renderer_fill(s,x,y,renderer_cell_width(font,style),renderer_cell_height(font,style),style->background);
    struct legacy_sink context={s,style,x,y};renderer_cluster_glyphs(font,text,bytes,legacy_glyph,&context);
}
