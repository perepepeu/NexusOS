#include <graphics_text.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint8_t a[64*64*4+64*7+2],b[sizeof a];
static struct gfx_surface surface(uint8_t *p) { return (struct gfx_surface){p+1,sizeof a-2,64,64,64*4+7,GFX_XRGB8888}; }
static void reset(uint8_t *p) { memset(p,0xa5,sizeof a);struct gfx_surface s=surface(p);struct gfx_context c;assert(gfx_context_init(&c,&s));assert(gfx_clear(&c,0xff000000)); }
static void guard(const uint8_t *p) { assert(p[0]==0xa5 && p[sizeof a-1]==0xa5);for (unsigned int y=0;y<64;++y) for (unsigned int x=256;x<263;++x) assert(p[1+y*263+x]==0xa5); }
static void put32(uint8_t *p,uint32_t n) { for (unsigned int i=0;i<4;++i) p[i]=(uint8_t)(n>>(8*i)); }
int main(void) {
    const struct bitmap_font *font=font_builtin();struct gfx_text_options o=gfx_text_defaults();struct gfx_text_metrics m;
    assert(gfx_text_measure(font,&o,"ação",strlen("ação"),64,&m) && m.width==32 && m.height==18 && m.clusters==4 && m.lines==1);
    assert(gfx_text_measure(font,&o,"ab\r\nc",5,64,&m) && m.width==16 && m.height==36 && m.lines==2);
    assert(gfx_text_measure(font,&o,"ab\n",3,64,&m) && m.height==36 && m.lines==2);
    assert(gfx_text_measure(font,&o,NULL,0,64,&m) && !m.width && !m.height && !m.lines);
    assert(gfx_text_measure(font,&o,"\tA",2,64,&m) && m.width==40);
    o.wrap=GFX_TEXT_WRAP_GRAPHEME;assert(gfx_text_measure(font,&o,"abcde",5,16,&m) && m.width==16 && m.height==54 && m.lines==3);
    assert(gfx_text_measure(font,&o,"e\xcc\x81x",4,8,&m) && m.width==8 && m.lines==2 && m.clusters==2);
    o.wrap=GFX_TEXT_WRAP_WORD;assert(gfx_text_measure(font,&o,"um dois",7,32,&m) && m.width==32 && m.lines==2);
    o=gfx_text_defaults();o.style.foreground=0xffffffff;
    for (int h=0;h<3;++h) for (int v=0;v<3;++v) {
        reset(a);reset(b);struct gfx_surface sa=surface(a),sb=surface(b);struct gfx_context c;assert(gfx_context_init(&c,&sa));
        o.horizontal=(enum gfx_text_horizontal)h;o.vertical=(enum gfx_text_vertical)v;
        assert(gfx_text_draw(&c,(struct gfx_rect){10,5,40,36},font,&o,"A",1,&m));
        struct text_surface legacy={sb.pixels,sb.bytes,64,64,sb.pitch,8,16,8,8,8,0};
        struct text_style style={0xffffff,0,1,0,2};
        renderer_cluster(&legacy,font,&style,(size_t)(10+(h==0 ? 0:h==1 ? 16:32)),(size_t)(5+(v==0 ? 0:v==1 ? 9:18)),"A",1);
        assert(!memcmp(a,b,sizeof a));guard(a);
    }
    reset(a);reset(b);o=gfx_text_defaults();struct gfx_surface sa=surface(a),sb=surface(b);struct gfx_context ca,cb;
    assert(gfx_context_init(&ca,&sa) && gfx_context_init(&cb,&sb));
    assert(gfx_text_draw(&ca,(struct gfx_rect){2,2,40,40},font,&o,"é",2,NULL));
    assert(gfx_text_draw(&cb,(struct gfx_rect){2,2,40,40},font,&o,"e\xcc\x81",3,NULL));assert(!memcmp(a,b,sizeof a));
    reset(a);assert(gfx_set_clip(&ca,(struct gfx_rect){4,4,10,6}));struct gfx_rect saved=ca.clip;
    assert(gfx_text_draw(&ca,(struct gfx_rect){-1,-1,40,40},font,&o,"AAAA",4,NULL));assert(!memcmp(&saved,&ca.clip,sizeof saved));
    for (int y=0;y<64;++y) for (int x=0;x<64;++x) if (x<4 || x>=14 || y<4 || y>=10) { uint32_t c;assert(gfx_get_pixel(&sa,x,y,&c) && c==0xff000000); }
    assert(gfx_text_draw(&ca,(struct gfx_rect){INT32_MIN,INT32_MAX,8192,8192},font,&o,"A",1,NULL));guard(a);
    reset(a);o.background=true;o.style.background=0xff123456;memcpy(b,a,sizeof a);
    const char *bad[]={"\xc0\x80","\xed\xa0\x80","\xf4\x90\x80\x80","\xe2\x82","\x1b[31m"};
    for (unsigned int i=0;i<5;++i) assert(!gfx_text_draw(&ca,(struct gfx_rect){0,0,64,64},font,&o,bad[i],strlen(bad[i]),NULL) && !memcmp(a,b,sizeof a));
    struct bitmap_font invalid=*font;invalid.builtin=false;invalid.height=65;
    assert(!gfx_text_measure(&invalid,&o,"A",1,64,&m));
    char lines[GFX_TEXT_MAX_LINES+1];memset(lines,'\n',sizeof lines);assert(!gfx_text_measure(font,&o,lines,sizeof lines,64,&m));
    /* A valid tiny PSF without precomposed e-acute: overlapping base/mark must
     * union before alpha, not blend the same foreground twice. */
    uint8_t psf[43]={0};put32(psf,0x864ab572);put32(psf+8,32);put32(psf+12,1);put32(psf+16,2);put32(psf+20,3);put32(psf+24,3);put32(psf+28,3);
    psf[32]=psf[33]=psf[34]=psf[35]=0x40;const uint8_t table[]={'e',0xff,0xcc,0x81,0xff};memcpy(psf+38,table,sizeof table);
    struct bitmap_font tiny;assert(psf2_open(&tiny,psf,sizeof psf)==FONT_OK);struct font_alias aliases[2];assert(psf2_index(&tiny,aliases,2)==FONT_OK);
    reset(a);assert(gfx_context_init(&ca,&sa));o=gfx_text_defaults();o.style.foreground=0x80ffffff;o.style.vspace=0;
    assert(gfx_text_draw(&ca,(struct gfx_rect){0,0,3,3},&tiny,&o,"e\xcc\x81",3,NULL));
    for (int y=0;y<3;++y) for (int x=0;x<3;++x) { uint32_t c;assert(gfx_get_pixel(&sa,x,y,&c) && c==(x==1 ? 0xff808080:0xff000000)); }
    /* Thousands of combining marks still belong to one grapheme; they must
     * not bypass the work budget for an unindexed font's linear table scans. */
    uint8_t large[10049]={0};memcpy(large,psf,32);put32(large+16,1);put32(large+20,16);put32(large+24,16);put32(large+28,8);
    memset(large+48,'A',10000);large[10048]=0xff;struct bitmap_font unindexed;
    assert(psf2_open(&unindexed,large,sizeof large)==FONT_OK);
    char combining[14001];combining[0]='e';for (size_t i=1;i<sizeof combining;i+=2) { combining[i]=(char)0xcc;combining[i+1]=(char)0x81; }
    assert(!gfx_text_measure(&unindexed,&o,combining,sizeof combining,64,&m));
    guard(a);puts("OK: Unicode/Terminus/PSF2 text, exact legacy pixels, NFC/NFD/alpha union, metrics/alignment, word/grapheme wrapping, clipping and invalid input/fonts/work limits.");
}
