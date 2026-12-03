#include <ui_style.h>
#include <utf8.h>
#include <grapheme.h>
#include <font.h>
#include <runtime.h>
struct ui_glyph { uint16_t cp,size;uint32_t offset;uint8_t w,h;int8_t x,y;uint16_t advance; };
#include <ui_atlas.inc>
static const struct ui_glyph *glyph(uint32_t cp,unsigned int size) {
    if(size!=UI_HEADING)size=UI_BODY;
    if(cp>=32 && cp<127)return &ui_glyphs[(size==UI_HEADING ? 191:0)+cp-32];
    if(cp>=160 && cp<256)return &ui_glyphs[(size==UI_HEADING ? 191:0)+95+cp-160];
    return NULL;
}
/* Reuse Unicode composition for decomposed Latin accents. Other scripts retain
 * the builtin fallback; unsupported glyphs use its replacement character. */
static size_t cluster(const char *s,size_t n,size_t at,uint32_t *cp) {
    size_t z=utf8_decode(s+at,n-at,cp);if(!z){*cp=0xfffd;return at+1;}size_t end=grapheme_next(s,n,at),p=at+z;
    while(p<end){uint32_t mark;z=utf8_decode(s+p,end-p,&mark);if(!z)break;uint32_t composed=unicode_compose(*cp,mark);if(composed)*cp=composed;p+=z;}
    return end>at ? end:at+1;
}
uint32_t ui_text_width(const char *s,unsigned int size) {
    if(!s)return 0;
    size_t n=strlen(s);uint32_t width=0;
    for(size_t i=0;i<n;){uint32_t cp;i=cluster(s,n,i,&cp);const struct ui_glyph *g=glyph(cp,size);uint32_t advance=g ? g->advance:8*64;if(UINT32_MAX-width<advance)return UINT32_MAX;width+=advance;}
    return width/64+(width%64!=0);
}
void ui_text(struct gfx_context *ctx,struct gfx_rect box,const char *s,uint32_t color,unsigned int size,bool center) {
    if(!ctx || !s || !box.width || !box.height)return;
    struct gfx_context c=*ctx;struct gfx_rect old=c.clip;
    int64_t left=box.x>old.x ? box.x:old.x,top=box.y>old.y ? box.y:old.y;
    int64_t right=(int64_t)box.x+box.width,bottom=(int64_t)box.y+box.height;
    if(right>(int64_t)old.x+old.width)right=(int64_t)old.x+old.width;
    if(bottom>(int64_t)old.y+old.height)bottom=(int64_t)old.y+old.height;
    if(right<=left || bottom<=top || !gfx_set_clip(&c,(struct gfx_rect){(int32_t)left,(int32_t)top,(uint32_t)(right-left),(uint32_t)(bottom-top)}))return;
    uint32_t measured=ui_text_width(s,size);int64_t pen=(int64_t)box.x*64;
    if(center && measured<box.width)pen+=(int64_t)(box.width-measured)*32;
    int32_t y=box.y+((int32_t)box.height-(size==UI_HEADING ? 24:18))/2;size_t n=strlen(s);
    for(size_t i=0;i<n;){uint32_t cp;i=cluster(s,n,i,&cp);const struct ui_glyph *g=glyph(cp,size);int32_t x=(int32_t)(pen/64);
        if(x>=(int64_t)c.clip.x+c.clip.width)break;
        if(g){for(unsigned int row=0;row<g->h;++row){int32_t yy=y+g->y+(int32_t)row;if(yy<c.clip.y || yy>=(int64_t)c.clip.y+c.clip.height)continue;
            for(unsigned int col=0;col<g->w;++col){uint32_t alpha=ui_coverage[g->offset+row*g->w+col]*(color>>24)/255;if(alpha)(void)gfx_put_pixel(&c,x+g->x+(int32_t)col,yy,(color&0xffffff)|(alpha<<24));}}
            pen+=g->advance;
        }else {struct glyph_bitmap b=font_get(font_builtin(),cp);for(unsigned int row=0;row<b.height;++row)for(unsigned int col=0;col<b.width;++col)if(b.bytes[row*b.stride+col/8]&(0x80u>>(col&7)))(void)gfx_put_pixel(&c,x+(int32_t)col,y+(int32_t)row,color);pen+=8*64;}
    }
}
size_t ui_font_bytes(void){return sizeof ui_glyphs+sizeof ui_coverage;}
