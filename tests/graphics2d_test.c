#include <graphics2d.h>
#include <renderer.h>
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WHITE 0xffffffffu
#define BLACK 0xff000000u
struct fixture { unsigned char *storage; struct gfx_surface s; struct gfx_context c; };
static struct fixture fixture(size_t w,size_t h,enum gfx_format format) {
    size_t pitch=w*4+7,bytes=pitch*h;
    unsigned char *p=malloc(bytes+32); assert(p); memset(p,0xa5,bytes+32);
    struct fixture f={0};f.storage=p;f.s=(struct gfx_surface){p+17,bytes,w,h,pitch,format};
    assert(gfx_context_init(&f.c,&f.s)); assert(gfx_clear(&f.c,BLACK)); return f;
}
static void guard(const struct fixture *f) {
    for (size_t i=0;i<17;++i) assert(f->storage[i]==0xa5);
    for (size_t i=0;i<15;++i) assert(f->storage[17+f->s.bytes+i]==0xa5);
    for (size_t y=0;y<f->s.height;++y) for (size_t x=f->s.width*4;x<f->s.pitch;++x) assert(f->s.pixels[y*f->s.pitch+x]==0xa5);
}
static void done(struct fixture *f) { guard(f);free(f->storage); }
static uint32_t at(const struct fixture *f,int x,int y) { uint32_t color=0;assert(gfx_get_pixel(&f->s,x,y,&color));return color; }
static void bitmap(const struct fixture *f,const char *expected) {
    assert(strlen(expected)==f->s.width*f->s.height);
    for (size_t y=0;y<f->s.height;++y) for (size_t x=0;x<f->s.width;++x) assert(at(f,(int)x,(int)y)==(expected[y*f->s.width+x]=='#' ? WHITE:BLACK));
}
static void validation(void) {
    struct fixture f=fixture(4,3,GFX_ARGB8888);struct gfx_surface s=f.s;
    assert(gfx_surface_valid(&s));
    s.width=0;assert(!gfx_surface_valid(&s));s=f.s;s.height=0;assert(!gfx_surface_valid(&s));
    s=f.s;s.width=GFX_MAX_DIMENSION+1;assert(!gfx_surface_valid(&s));
    s=f.s;s.pitch=15;assert(!gfx_surface_valid(&s));
    s=f.s;s.pitch=SIZE_MAX;assert(!gfx_surface_valid(&s));
    s=f.s;s.bytes--;assert(!gfx_surface_valid(&s));
    s=f.s;s.format=(enum gfx_format)999;assert(!gfx_surface_valid(&s));
    s=f.s;s.pixels=(void *)(UINTPTR_MAX-8);assert(!gfx_surface_valid(&s));
    assert(!gfx_surface_valid(NULL));assert(!gfx_context_init(NULL,&f.s));
    uint32_t out=123;assert(!gfx_get_pixel(&f.s,-1,0,&out) && out==123);
    assert(!gfx_get_pixel(&f.s,0,3,&out));assert(!gfx_get_pixel(&f.s,0,0,NULL));
    assert(!gfx_fill_rect(&f.c,(struct gfx_rect){0,0,UINT32_MAX,2},WHITE));
    assert(gfx_fill_rect(&f.c,(struct gfx_rect){INT32_MAX,INT32_MAX,100,100},WHITE));
    assert(gfx_fill_rect(&f.c,(struct gfx_rect){INT32_MIN,INT32_MIN,100,100},WHITE));
    bitmap(&f,"............");
    f.c.clip=(struct gfx_rect){-1,0,1,1};assert(!gfx_put_pixel(&f.c,0,0,WHITE));
    done(&f);
}
static void formats_and_alpha(void) {
    for (enum gfx_format format=GFX_XRGB8888;format<=GFX_ABGR8888;++format) {
        struct fixture f=fixture(2,1,format);assert(gfx_clear(&f.c,0x80402010));
        const unsigned char rgb[]={0x10,0x20,0x40,0x80},bgr[]={0x40,0x20,0x10,0x80};
        const unsigned char *expected=(format==GFX_XBGR8888 || format==GFX_ABGR8888) ? bgr:rgb;
        assert(!memcmp(f.s.pixels,expected,3));assert(f.s.pixels[3]==(format>=GFX_ARGB8888 ? 0x80:0));
        assert(at(&f,0,0)==(format>=GFX_ARGB8888 ? 0x80402010:0xff402010));
        assert(gfx_clear(&f.c,0xff0000ff));assert(gfx_put_pixel(&f.c,0,0,0x80ff0000));assert(at(&f,0,0)==0xff80007f);
        assert(gfx_put_pixel(&f.c,0,0,0x00ffffff));assert(at(&f,0,0)==0xff80007f);
        assert(gfx_put_pixel(&f.c,1,0,WHITE));assert(at(&f,1,0)==WHITE);
        if (format>=GFX_ARGB8888) {
            assert(gfx_clear(&f.c,0));assert(gfx_put_pixel(&f.c,0,0,0x80402010));assert(at(&f,0,0)==0x80402010);
            assert(gfx_clear(&f.c,0x800000ff));assert(gfx_put_pixel(&f.c,0,0,0x80ff0000));assert(at(&f,0,0)==0xc0aa0055);
        }
        done(&f);
    }
}
static void rectangles_and_clips(void) {
    struct fixture f=fixture(5,4,GFX_ARGB8888);
    assert(gfx_fill_rect(&f.c,(struct gfx_rect){-2,-1,4,3},WHITE));bitmap(&f,"##..." "##..." "....." ".....");
    assert(gfx_clear(&f.c,BLACK));assert(gfx_set_clip(&f.c,(struct gfx_rect){1,1,3,2}));
    assert(gfx_fill_rect(&f.c,(struct gfx_rect){-9,-9,30,30},WHITE));bitmap(&f,"......###..###......");
    assert(gfx_set_clip(&f.c,(struct gfx_rect){0,0,5,4}));assert(gfx_clear(&f.c,BLACK));
    assert(gfx_rect_outline(&f.c,(struct gfx_rect){0,0,5,4},WHITE));bitmap(&f,"######...##...######");
    assert(gfx_clear(&f.c,BLACK));assert(gfx_rect_outline(&f.c,(struct gfx_rect){2,0,1,4},0x80ffffff));
    for (int y=0;y<4;++y) assert(at(&f,2,y)==0xff808080); /* Corners painted once. */
    assert(gfx_set_clip(&f.c,(struct gfx_rect){INT32_MAX,0,5,4}));
    assert(gfx_clear(&f.c,WHITE));assert(at(&f,0,0)==BLACK);
    assert(gfx_set_clip(&f.c,(struct gfx_rect){-1,-1,3,3}));assert(f.c.clip.width==2 && f.c.clip.height==2);
    done(&f);
}
static void lines(void) {
    struct fixture f=fixture(5,5,GFX_ARGB8888);
    assert(gfx_line(&f.c,INT32_MIN,INT32_MIN,INT32_MAX,INT32_MAX,WHITE));bitmap(&f,"#.....#.....#.....#.....#");
    assert(gfx_clear(&f.c,BLACK));assert(gfx_line(&f.c,INT32_MAX,2,INT32_MIN,2,WHITE));bitmap(&f,"..........#####..........");
    assert(gfx_clear(&f.c,BLACK));assert(gfx_line(&f.c,4,0,0,4,WHITE));bitmap(&f,"....#...#...#...#...#....");
    assert(gfx_clear(&f.c,BLACK));assert(gfx_line(&f.c,0,0,4,2,WHITE));bitmap(&f,"#...." ".##.." "...##" "....." ".....");
    assert(gfx_clear(&f.c,BLACK));assert(gfx_line(&f.c,-9,3,-1,3,WHITE));
    assert(gfx_line(&f.c,2,2,2,2,0x80ffffff));assert(at(&f,2,2)==0xff808080);
    done(&f);
}
static void shapes(void) {
    struct fixture f=fixture(5,5,GFX_ARGB8888);
    assert(gfx_circle(&f.c,2,2,2,WHITE,true,false));bitmap(&f,"..#...###.#####.###...#..");
    assert(gfx_clear(&f.c,BLACK));assert(gfx_circle(&f.c,2,2,2,WHITE,false,false));bitmap(&f,"..#...#.#.#...#.#.#...#..");
    assert(gfx_clear(&f.c,BLACK));assert(gfx_circle(&f.c,2,2,0,WHITE,true,true));assert(at(&f,2,2)==WHITE);
    assert(!gfx_circle(&f.c,0,0,UINT32_MAX,WHITE,true,true));
    assert(gfx_circle(&f.c,INT32_MIN,INT32_MIN,2,WHITE,true,true));done(&f);
    f=fixture(5,3,GFX_ARGB8888);assert(gfx_ellipse(&f.c,(struct gfx_rect){0,0,5,3},WHITE,true,false));bitmap(&f,".###.#####.###.");
    assert(gfx_clear(&f.c,BLACK));assert(gfx_ellipse(&f.c,(struct gfx_rect){0,0,5,3},WHITE,false,false));bitmap(&f,".###.#...#.###.");done(&f);
    f=fixture(4,4,GFX_ARGB8888);assert(gfx_round_rect(&f.c,(struct gfx_rect){0,0,4,4},2,WHITE,true,false));bitmap(&f,".##.########.##.");
    assert(gfx_clear(&f.c,BLACK));assert(gfx_round_rect(&f.c,(struct gfx_rect){0,0,4,4},99,WHITE,false,false));bitmap(&f,".##.#..##..#.##.");done(&f);
    f=fixture(3,3,GFX_ARGB8888);assert(gfx_circle(&f.c,1,1,1,WHITE,true,true));
    const unsigned int gray[]={16,128,16,128,255,128,16,128,16};
    for (int y=0;y<3;++y) for (int x=0;x<3;++x) assert(at(&f,x,y)==(BLACK|gray[y*3+x]*0x010101u));
    /* AA on transparent target keeps straight RGB, coverage is alpha. */
    assert(gfx_clear(&f.c,0));assert(gfx_circle(&f.c,1,1,1,WHITE,true,true));assert(at(&f,0,0)==0x10ffffff);done(&f);
    f=fixture(3,3,GFX_ARGB8888);assert(gfx_ellipse(&f.c,(struct gfx_rect){0,0,3,3},WHITE,true,true));
    const unsigned int ellipse_gray[]={128,255,128,255,255,255,128,255,128};
    for (int y=0;y<3;++y) for (int x=0;x<3;++x) assert(at(&f,x,y)==(BLACK|ellipse_gray[y*3+x]*0x010101u));
    done(&f);
    f=fixture(4,4,GFX_ARGB8888);assert(gfx_round_rect(&f.c,(struct gfx_rect){0,0,4,4},2,WHITE,true,true));
    const unsigned int round_gray[]={96,239,239,96,239,255,255,239,239,255,255,239,96,239,239,96};
    for (int y=0;y<4;++y) for (int x=0;x<4;++x) assert(at(&f,x,y)==(BLACK|round_gray[y*4+x]*0x010101u));
    done(&f);
}
static void gradients(void) {
    struct fixture f=fixture(5,3,GFX_ARGB8888);
    assert(gfx_gradient(&f.c,(struct gfx_rect){0,0,5,3},BLACK,WHITE,false));
    const unsigned int gray[]={0,64,128,191,255};
    for (int y=0;y<3;++y) for (int x=0;x<5;++x) assert(at(&f,x,y)==(BLACK|gray[x]*0x010101u));
    assert(gfx_clear(&f.c,BLACK));assert(gfx_gradient(&f.c,(struct gfx_rect){0,-1,5,5},BLACK,WHITE,true));
    for (int y=0;y<3;++y) assert(at(&f,0,y)==(BLACK|gray[y+1]*0x010101u));
    assert(gfx_gradient(&f.c,(struct gfx_rect){2,1,1,1},0xffff0000,0xff0000ff,true));assert(at(&f,2,1)==0xffff0000);done(&f);
}
static void blits(void) {
    struct fixture f=fixture(5,4,GFX_ARGB8888);
    uint32_t snapshot[20];
    for (int dy=-4;dy<=4;++dy) for (int dx=-5;dx<=5;++dx) for (int negative=0;negative<2;++negative) {
        for (int y=0;y<4;++y) for (int x=0;x<5;++x) {
            snapshot[y*5+x]=BLACK|(unsigned int)(y*5+x+1);
            assert(gfx_put_pixel(&f.c,x,y,snapshot[y*5+x]));
        }
        struct gfx_rect r={negative ? -1:0,negative ? -1:0,5,4};
        assert(gfx_blit(&f.c,dx,dy,&f.s,r,GFX_COPY));
        for (int y=0;y<4;++y) for (int x=0;x<5;++x) {
            int u=x-dx,v=y-dy,sx=r.x+u,sy=r.y+v;uint32_t expected=snapshot[y*5+x];
            if (u>=0 && u<5 && v>=0 && v<4 && sx>=0 && sx<5 && sy>=0 && sy<4) expected=snapshot[sy*5+sx];
            assert(at(&f,x,y)==expected);
        }
        guard(&f);
    }
    assert(!gfx_blit(&f.c,0,0,&f.s,(struct gfx_rect){0,0,5,4},GFX_SOURCE_OVER));
    struct gfx_surface alias=f.s;alias.pitch--;alias.height=1;
    assert(!gfx_blit(&f.c,0,0,&alias,(struct gfx_rect){0,0,1,1},GFX_COPY));
    done(&f);
    struct fixture source=fixture(2,2,GFX_ABGR8888),target=fixture(3,3,GFX_ARGB8888);
    assert(gfx_clear(&source.c,0x80ff0000));assert(gfx_clear(&target.c,0xff0000ff));
    assert(gfx_blit(&target.c,1,1,&source.s,(struct gfx_rect){0,0,2,2},GFX_SOURCE_OVER));
    assert(at(&target,0,0)==0xff0000ff && at(&target,1,1)==0xff80007f);
    assert(gfx_blit(&target.c,-1,-1,&source.s,(struct gfx_rect){0,0,2,2},GFX_COPY));assert(at(&target,0,0)==0x80ff0000);
    done(&source);done(&target);
}
static void resizing(void) {
    struct fixture s=fixture(2,2,GFX_ARGB8888),t=fixture(4,4,GFX_XBGR8888),small=fixture(1,1,GFX_ARGB8888);
    const uint32_t colors[]={0xffff0000,0xff00ff00,0xff0000ff,WHITE};
    for (int y=0;y<2;++y) for (int x=0;x<2;++x) assert(gfx_put_pixel(&s.c,x,y,colors[y*2+x]));
    assert(gfx_resize(&t.c,&s.s));for (int y=0;y<4;++y) for (int x=0;x<4;++x) assert(at(&t,x,y)==colors[(y/2)*2+x/2]);
    assert(gfx_resize(&small.c,&t.s));assert(at(&small,0,0)==colors[0]);assert(!gfx_resize(&s.c,&s.s));
    assert(gfx_set_clip(&t.c,(struct gfx_rect){1,1,1,1}));assert(gfx_clear(&s.c,WHITE));assert(gfx_resize(&t.c,&s.s));
    assert(at(&t,1,1)==WHITE && at(&t,0,0)==colors[0]);done(&s);done(&t);done(&small);
}
static void shadows(void) {
    struct fixture f=fixture(5,5,GFX_ARGB8888);struct gfx_rect r={2,2,1,1};
    size_t needed=gfx_shadow_scratch(&f.c,r,0,1,0,0);assert(needed==50);
    unsigned char scratch[52];memset(scratch,0xa5,sizeof scratch);
    assert(!gfx_shadow(&f.c,r,0,1,0,0,WHITE,scratch+1,needed-1));assert(at(&f,2,2)==BLACK);
    assert(!gfx_shadow(&f.c,r,0,1,0,0,WHITE,f.s.pixels,f.s.bytes));
    assert(gfx_shadow(&f.c,r,0,1,0,0,WHITE,scratch+1,needed));assert(scratch[0]==0xa5 && scratch[51]==0xa5);
    for (int y=0;y<5;++y) for (int x=0;x<5;++x) assert(at(&f,x,y)==(x>=1 && x<=3 && y>=1 && y<=3 ? 0xff1c1c1c:BLACK));
    assert(gfx_clear(&f.c,BLACK));assert(gfx_set_clip(&f.c,(struct gfx_rect){1,1,1,1}));
    assert(gfx_shadow(&f.c,r,0,1,0,0,WHITE,scratch+1,needed));assert(at(&f,1,1)==0xff1c1c1c && at(&f,2,2)==BLACK);
    assert(gfx_shadow_scratch(&f.c,r,0,65,0,0)==0);assert(!gfx_shadow(&f.c,r,0,65,0,0,WHITE,scratch,52));
    assert(gfx_shadow(&f.c,r,0,1,INT32_MAX,INT32_MIN,WHITE,NULL,0));done(&f);
    f=fixture(4,4,GFX_ARGB8888);r=(struct gfx_rect){1,1,2,2};
    needed=gfx_shadow_scratch(&f.c,r,0,1,0,0);unsigned char *larger=malloc(needed);assert(larger);
    assert(gfx_shadow(&f.c,r,0,1,0,0,WHITE,larger,needed));
    const unsigned int gray[]={28,57,57,28,57,113,113,57,57,113,113,57,28,57,57,28};
    for (int y=0;y<4;++y) for (int x=0;x<4;++x) assert(at(&f,x,y)==(BLACK|gray[y*4+x]*0x010101u));
    free(larger);done(&f);
}
static void clip_invariance(void) {
    struct fixture full=fixture(7,7,GFX_ARGB8888),clipped=fixture(7,7,GFX_ARGB8888);
    struct gfx_rect r={-1,0,7,6};
    for (unsigned int kind=0;kind<3;++kind) for (unsigned int aa=0;aa<2;++aa) for (unsigned int filled=0;filled<2;++filled) {
        assert(gfx_clear(&full.c,BLACK));assert(gfx_set_clip(&clipped.c,(struct gfx_rect){0,0,7,7}));assert(gfx_clear(&clipped.c,BLACK));
        assert(gfx_set_clip(&clipped.c,(struct gfx_rect){2,1,3,4}));
        struct gfx_context *contexts[]={&full.c,&clipped.c};
        for (unsigned int i=0;i<2;++i) {
            if (kind==0) assert(gfx_ellipse(contexts[i],r,0xc0abcdef,filled,aa));
            if (kind==1) assert(gfx_circle(contexts[i],2,3,3,0xc0abcdef,filled,aa));
            if (kind==2) assert(gfx_round_rect(contexts[i],r,2,0xc0abcdef,filled,aa));
        }
        for (int y=0;y<7;++y) for (int x=0;x<7;++x) assert(at(&clipped,x,y)==(x>=2 && x<5 && y>=1 && y<5 ? at(&full,x,y):BLACK));
    }
    done(&full);done(&clipped);
}
static unsigned int random_state=0x19760123;
static unsigned int random32(void) { random_state=random_state*1664525u+1013904223u;return random_state; }
static int32_t coord(void) {
    const int32_t edges[]={INT32_MIN,INT32_MAX,-8192,-9,-1,0,1,7,8192};return edges[random32()%9];
}
static void hostile_coordinates(void) {
    struct fixture f=fixture(9,7,GFX_ARGB8888);
    for (unsigned int i=0;i<2500;++i) {
        struct gfx_rect r={coord(),coord(),random32()%8193,random32()%8193};uint32_t color=random32();
        assert(gfx_fill_rect(&f.c,r,color));assert(gfx_rect_outline(&f.c,r,color));
        assert(gfx_line(&f.c,coord(),coord(),coord(),coord(),color));
        assert(gfx_ellipse(&f.c,r,color,true,i%2));assert(gfx_round_rect(&f.c,r,random32()%8193,color,false,i%2));
        assert(gfx_circle(&f.c,coord(),coord(),random32()%4096,color,true,i%2));assert(gfx_gradient(&f.c,r,color,~color,i%2));
        guard(&f);
    }
    done(&f);
}
static void text_bridge(void) {
    struct fixture f=fixture(20,20,GFX_XRGB8888);
    struct text_surface text={f.s.pixels,f.s.bytes,20,20,f.s.pitch,8,16,8,8,8,0};
    struct gfx_surface s={0};assert(gfx_surface_from_text(&s,&text));assert(s.pixels==text.pixels && s.format==GFX_XRGB8888);
    renderer_fill(&text,0,0,20,20,0x123456);assert(at(&f,19,19)==0xff123456);
    const struct text_style style={0xffffff,0,1,0,0};
    renderer_cluster(&text,font_builtin(),&style,0,0,"A",1);
    bool foreground=false;for (int y=0;y<16;++y) for (int x=0;x<8;++x) if (at(&f,x,y)==WHITE) foreground=true;
    assert(foreground);text.rs=0;text.bs=16;assert(gfx_surface_from_text(&s,&text) && s.format==GFX_XBGR8888);
    text.rm=5;assert(!gfx_surface_from_text(&s,&text));done(&f);
}
int main(void) {
    validation();formats_and_alpha();rectangles_and_clips();lines();shapes();gradients();blits();resizing();shadows();clip_invariance();hostile_coordinates();text_bridge();
    puts("OK: 2D exact pixels, formats, straight alpha, clipping, shapes/AA, gradients, shadows, overlapping copies, resize and hostile coordinates; padding/canaries intact.");
}
