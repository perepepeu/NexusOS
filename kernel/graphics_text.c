#include <graphics_text.h>
#include <grapheme.h>
#include <utf8.h>
struct line { size_t start,end,next,cells;bool newline; };
struct mask { uint8_t bits[64][4]; };
struct gfx_text_options gfx_text_defaults(void) {
    return (struct gfx_text_options){.style={0xffe8ebef,0xff1b1e23,1,0,2},.horizontal=GFX_TEXT_LEFT,.vertical=GFX_TEXT_TOP,.wrap=GFX_TEXT_NO_WRAP};
}
static bool font_valid(const struct bitmap_font *f) {
    if (f==font_builtin()) return true;
    if (!f || f->builtin || !f->file || !f->bitmaps || !f->file_bytes || f->file_bytes>FONT_FILE_MAX ||
        (uintptr_t)f->file>UINTPTR_MAX-f->file_bytes || !f->width || f->width>32 || !f->height || f->height>64 ||
        !f->count || f->count>65536 || f->stride!=(f->width+7)/8 || f->glyph_bytes!=f->stride*f->height || f->alias_count>FONT_ALIASES_MAX) return false;
    uintptr_t base=(uintptr_t)f->file,data=(uintptr_t)f->bitmaps;
    return data>=base && data-base<=f->file_bytes && (size_t)f->count*f->glyph_bytes<=f->file_bytes-(data-base) &&
        (!f->unicode || ((uintptr_t)f->unicode>=base && (uintptr_t)f->unicode-base<=f->file_bytes && f->unicode_bytes<=f->file_bytes-((uintptr_t)f->unicode-base)));
}
static bool options_valid(const struct gfx_text_options *o) {
    return o && o->style.scale>=1 && o->style.scale<=4 && o->style.hspace<=16 && o->style.vspace<=16 &&
        o->horizontal>=GFX_TEXT_LEFT && o->horizontal<=GFX_TEXT_RIGHT && o->vertical>=GFX_TEXT_TOP && o->vertical<=GFX_TEXT_BOTTOM &&
        o->wrap>=GFX_TEXT_NO_WRAP && o->wrap<=GFX_TEXT_WRAP_WORD;
}
static bool input_valid(const char *s,size_t bytes) {
    if (bytes>GFX_TEXT_MAX_BYTES || (!s && bytes) || (s && (uintptr_t)s>UINTPTR_MAX-bytes)) return false;
    for (size_t at=0;at<bytes;) {
        uint32_t c;size_t n=utf8_decode(s+at,bytes-at,&c);
        if (!n || (n==1 && c==0xfffd) || (c<32 && c!='\n' && c!='\r' && c!='\t') || c==127) return false;
        at+=n;
    }
    return true;
}
static struct line next_line(const char *s,size_t bytes,size_t start,size_t limit,enum gfx_text_wrap wrap) {
    struct line out={.start=start,.end=start,.next=start};size_t at=start,cells=0,break_at=start,break_next=start,break_cells=0;
    while (at<bytes) {
        if (s[at]=='\n' || s[at]=='\r') {
            size_t next=at+1;if (s[at]=='\r' && next<bytes && s[next]=='\n') ++next;
            return (struct line){start,at,next,cells,true};
        }
        size_t end=grapheme_next(s,bytes,at),columns=s[at]=='\t' ? 4-cells%4:1;
        if (wrap!=GFX_TEXT_NO_WRAP && cells && cells+columns>limit) {
            if (wrap==GFX_TEXT_WRAP_WORD && break_next>start) return (struct line){start,break_at,break_next,break_cells,false};
            return (struct line){start,at,at,cells,false};
        }
        if (s[at]==' ' || s[at]=='\t') { break_at=at;break_next=end;break_cells=cells; }
        cells+=columns;at=end;
    }
    out.end=out.next=at;out.cells=cells;return out;
}
bool gfx_text_measure(const struct bitmap_font *f,const struct gfx_text_options *o,const char *s,size_t bytes,size_t width,struct gfx_text_metrics *out) {
    if (!out || !font_valid(f) || !options_valid(o) || !input_valid(s,bytes)) return false;
    struct gfx_text_metrics m={0};size_t cw=renderer_cell_width(f,&o->style),ch=renderer_cell_height(f,&o->style),limit=width/cw;
    if (!limit) limit=1;
    size_t at=0;bool trailing=false;
    while (at<bytes || trailing) {
        if (++m.lines>GFX_TEXT_MAX_LINES) return false;
        struct line line=next_line(s,bytes,at,limit,o->wrap);
        if (line.cells*cw>m.width) m.width=line.cells*cw;
        for (size_t p=line.start;p<line.end;p=grapheme_next(s,bytes,p)) if (s[p]!='\t') ++m.clusters;
        at=line.next;trailing=line.newline;
    }
    /* Marks in one grapheme may each perform a font lookup. Bound scans by
     * scalar count for unindexed fonts, not just by the number of clusters. */
    if (f->unicode_bytes && (f->sequences || !f->index)) {
        size_t scans=f->sequences ? m.clusters:0;
        if (!f->index) for (size_t p=0;p<bytes;) { uint32_t scalar;p+=utf8_decode(s+p,bytes-p,&scalar);++scans; }
        if (scans>(64u*1024*1024)/f->unicode_bytes) return false;
    }
    m.height=m.lines*ch;*out=m;return true;
}
static void glyph_mask(void *context,const struct glyph_bitmap *g,bool mark) {
    struct mask *m=context;
    for (unsigned int y=0;y<g->height && y<64;++y) for (unsigned int x=0;x<g->width && x<32;++x) {
        bool set=g->present ? !!(g->bytes[y*g->stride+x/8]&(0x80u>>(x%8))):
            mark ? (y<3 && x<3 && y==x):(y==1 || y+2==g->height || x==1 || x+2==g->width);
        if (set) m->bits[y][x/8]|=(uint8_t)(0x80u>>(x%8));
    }
}
static void cluster(struct gfx_context *c,const struct bitmap_font *f,const struct gfx_text_options *o,int64_t x,int64_t y,const char *s,size_t bytes) {
    if (x+(int64_t)f->width*o->style.scale<=c->clip.x || y+(int64_t)f->height*o->style.scale<=c->clip.y ||
        x>=(int64_t)c->clip.x+c->clip.width || y>=(int64_t)c->clip.y+c->clip.height) return;
    struct mask mask={0};renderer_cluster_glyphs(f,s,bytes,glyph_mask,&mask);
    for (unsigned int row=0;row<f->height;++row) for (unsigned int col=0;col<f->width;++col) if (mask.bits[row][col/8]&(0x80u>>(col%8))) {
        int64_t px=x+(int64_t)col*o->style.scale,py=y+(int64_t)row*o->style.scale;
        int64_t x0=px>c->clip.x ? px:c->clip.x,y0=py>c->clip.y ? py:c->clip.y;
        int64_t x1=px+o->style.scale<(int64_t)c->clip.x+c->clip.width ? px+o->style.scale:(int64_t)c->clip.x+c->clip.width;
        int64_t y1=py+o->style.scale<(int64_t)c->clip.y+c->clip.height ? py+o->style.scale:(int64_t)c->clip.y+c->clip.height;
        if (x0<x1 && y0<y1) (void)gfx_fill_rect(c,(struct gfx_rect){(int32_t)x0,(int32_t)y0,(uint32_t)(x1-x0),(uint32_t)(y1-y0)},o->style.foreground);
    }
}
bool gfx_text_draw(struct gfx_context *context,struct gfx_rect box,const struct bitmap_font *f,const struct gfx_text_options *o,const char *s,size_t bytes,struct gfx_text_metrics *out) {
    struct gfx_text_metrics m;
    if (!context || !gfx_surface_valid(&context->surface) || context->clip.x<0 || context->clip.y<0 ||
        (uint64_t)context->clip.x+context->clip.width>context->surface.width || (uint64_t)context->clip.y+context->clip.height>context->surface.height ||
        box.width>GFX_MAX_DIMENSION || box.height>GFX_MAX_DIMENSION || !gfx_text_measure(f,o,s,bytes,box.width,&m)) return false;
    if (out) *out=m;
    int64_t x0=box.x>context->clip.x ? box.x:context->clip.x,y0=box.y>context->clip.y ? box.y:context->clip.y;
    int64_t x1=(int64_t)box.x+box.width<(int64_t)context->clip.x+context->clip.width ? (int64_t)box.x+box.width:(int64_t)context->clip.x+context->clip.width;
    int64_t y1=(int64_t)box.y+box.height<(int64_t)context->clip.y+context->clip.height ? (int64_t)box.y+box.height:(int64_t)context->clip.y+context->clip.height;
    if (x0>=x1 || y0>=y1) return true;
    struct gfx_context c=*context;(void)gfx_set_clip(&c,(struct gfx_rect){(int32_t)x0,(int32_t)y0,(uint32_t)(x1-x0),(uint32_t)(y1-y0)});
    if (o->background) (void)gfx_fill_rect(&c,box,o->style.background);
    size_t cw=renderer_cell_width(f,&o->style),ch=renderer_cell_height(f,&o->style),limit=box.width/cw,at=0,row=0;
    if (!limit) limit=1;
    int64_t y=box.y;if (o->vertical!=GFX_TEXT_TOP) y+=((int64_t)box.height-(int64_t)m.height)/(o->vertical==GFX_TEXT_MIDDLE ? 2:1);
    bool trailing=false;
    while (at<bytes || trailing) {
        struct line line=next_line(s,bytes,at,limit,o->wrap);int64_t x=box.x;
        if (o->horizontal!=GFX_TEXT_LEFT) x+=((int64_t)box.width-(int64_t)(line.cells*cw))/(o->horizontal==GFX_TEXT_CENTER ? 2:1);
        size_t column=0;
        for (size_t p=line.start;p<line.end;) {
            size_t end=grapheme_next(s,bytes,p);
            if (s[p]=='\t') column+=4-column%4;
            else { cluster(&c,f,o,x+(int64_t)(column*cw),y+(int64_t)(row*ch),s+p,end-p);++column; }
            p=end;
        }
        at=line.next;trailing=line.newline;++row;
    }
    return true;
}
