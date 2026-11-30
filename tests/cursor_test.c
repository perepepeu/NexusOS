#include <graphics_present.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct fixture { struct gfx_presenter p;struct gfx_surface output,base;uint8_t *storage,*clean;size_t live;uint64_t now; };
static void *allocate(void *arg,size_t bytes) { struct fixture *f=arg;void *p=malloc(bytes);assert(p);f->live+=bytes;return p; }
static void release(void *arg,void *p,size_t bytes) { struct fixture *f=arg;assert(f->live>=bytes);f->live-=bytes;free(p); }
static uint64_t clock_now(void *arg) { return ((struct fixture *)arg)->now; }
static uint64_t identity(void *arg) { (void)arg;return 1; }
static void init(struct fixture *f,enum gfx_format format) {
    memset(f,0,sizeof *f);size_t bytes=64*4*48+13*48;
    f->storage=malloc(bytes+32);f->clean=malloc(bytes);assert(f->storage && f->clean);memset(f->storage,0xa5,bytes+32);
    f->output=(struct gfx_surface){f->storage+17,bytes,64,48,64*4+13,format};
    struct gfx_context c;assert(gfx_context_init(&c,&f->output));
    for (int y=0;y<48;++y) for (int x=0;x<64;++x) assert(gfx_put_pixel(&c,x,y,0xff000000u|((uint32_t)(x*3+1)<<16)|((uint32_t)(y*5+1)<<8)|(uint32_t)(x+y+1)));
    memcpy(f->clean,f->output.pixels,bytes);f->base=f->output;f->base.pixels=f->clean;
    const struct gfx_present_ops ops={allocate,release,clock_now,identity,NULL};
    assert(gfx_present_init(&f->p,&f->output,(struct gfx_present_config){60,GFX_QUALITY_HIGH,false,GFX_PRESENT_MAX_BYTES},&ops,f)==GFX_PRESENT_OK);
}
static void guards(struct fixture *f) {
    for (size_t i=0;i<17;++i) assert(f->storage[i]==0xa5);
    for (size_t i=0;i<15;++i) assert(f->storage[17+f->output.bytes+i]==0xa5);
    for (size_t y=0;y<48;++y) for (size_t x=256;x<f->output.pitch;++x) assert(f->output.pixels[y*f->output.pitch+x]==0xa5);
}
static void oracle(struct fixture *f,const struct gfx_cursor *cursor) {
    uint8_t *expected=malloc(f->base.bytes);assert(expected);memcpy(expected,f->clean,f->base.bytes);
    struct gfx_surface surface=f->base;surface.pixels=expected;struct gfx_context c;assert(gfx_context_init(&c,&surface));
    assert(gfx_cursor_draw(&c,cursor));assert(!memcmp(expected,f->output.pixels,surface.bytes));free(expected);guards(f);
    /* Both scene buffers stay byte-exact and cursor-free. */
    for (unsigned int i=0;i<2;++i) for (size_t y=0;y<48;++y) assert(!memcmp(f->p.state.buffers[i].pixels+y*256,f->clean+y*f->base.pitch,256));
}
static void present(struct fixture *f) { uint64_t wait;f->now+=20000000;assert(gfx_present(&f->p,&wait)==GFX_PRESENT_OK); }
static void finish(struct fixture *f) {
    assert(gfx_present_destroy(&f->p)==GFX_PRESENT_OK);assert(!f->live);
    assert(!memcmp(f->output.pixels,f->clean,f->base.bytes));guards(f);free(f->storage);free(f->clean);
}
static void shapes(void) {
    unsigned char guarded[GFX_CURSOR_BYTES+2];memset(guarded,0xa5,sizeof guarded);
    struct gfx_surface s={guarded+1,GFX_CURSOR_BYTES,24,24,96,GFX_ARGB8888};uint32_t color;
    for (enum gfx_cursor_shape shape=0;shape<GFX_CURSOR_SHAPES;++shape) {
        assert(gfx_cursor_raster(shape,0,&s));size_t ink=0;
        for (int y=0;y<24;++y) for (int x=0;x<24;++x) { assert(gfx_get_pixel(&s,x,y,&color));if (color>>24) ++ink; }
        assert(ink>20 && ink<400 && guarded[0]==0xa5 && guarded[sizeof guarded-1]==0xa5);
    }
    assert(gfx_cursor_raster(GFX_CURSOR_ARROW,0,&s));assert(gfx_get_pixel(&s,2,2,&color) && color==0xff101216);
    assert(gfx_get_pixel(&s,3,4,&color) && color==0xffe8ebef);assert(gfx_get_pixel(&s,6,13,&color) && color==0xff80b8d9);
    assert(gfx_get_pixel(&s,0,0,&color) && color==0);
    assert(gfx_cursor_raster(GFX_CURSOR_TEXT,0,&s));assert(gfx_get_pixel(&s,11,11,&color) && color==0xff80b8d9);
    assert(gfx_get_pixel(&s,11,10,&color) && color==0xffe8ebef);
    assert(gfx_cursor_raster(GFX_CURSOR_WAIT,0,&s));assert(gfx_get_pixel(&s,11,4,&color) && color==0xff80b8d9);
    assert(gfx_cursor_raster(GFX_CURSOR_WAIT,1,&s));assert(gfx_get_pixel(&s,16,6,&color) && color==0xff80b8d9);
    assert(!gfx_cursor_raster(GFX_CURSOR_SHAPES,0,&s) && !gfx_cursor_raster(GFX_CURSOR_ARROW,8,&s));
    s.bytes--;assert(!gfx_cursor_raster(GFX_CURSOR_ARROW,0,&s));
}
static void movement(enum gfx_format format) {
    struct fixture f;init(&f,format);struct gfx_cursor c;assert(gfx_present_cursor_snapshot(&f.p,&c)==GFX_PRESENT_OK);
    assert(!c.visible && c.x==32 && c.y==24);assert(gfx_cursor_show(&c,true));
    assert(gfx_present_cursor_update(&f.p,&c)==GFX_PRESENT_OK);present(&f);oracle(&f,&c);
    const int32_t points[][2]={{0,0},{63,0},{63,47},{0,47},{30,24},{-1,INT32_MAX},{INT32_MIN,INT32_MIN}};
    for (unsigned int i=0;i<sizeof points/sizeof points[0];++i) {
        assert(gfx_cursor_move(&c,points[i][0],points[i][1],MOUSE_LEFT));assert(gfx_present_cursor_update(&f.p,&c)==GFX_PRESENT_OK);present(&f);oracle(&f,&c);
    }
    assert(gfx_cursor_hotspot(&c,23,23));assert(gfx_present_cursor_update(&f.p,&c)==GFX_PRESENT_OK);present(&f);oracle(&f,&c);
    assert(!gfx_cursor_hotspot(&c,24,0));
    assert(gfx_cursor_show(&c,false));assert(gfx_present_cursor_update(&f.p,&c)==GFX_PRESENT_OK);present(&f);oracle(&f,&c);
    struct mouse_event event={.x=20,.y=20,.buttons=MOUSE_RIGHT,.flags=MOUSE_QUEUE_LOST};assert(gfx_cursor_mouse(&c,&event));
    assert(gfx_present_cursor_update(&f.p,&c)==GFX_PRESENT_OK);uint64_t wait;assert(gfx_present(&f.p,&wait)==GFX_PRESENT_IDLE);
    struct gfx_cursor state;assert(gfx_present_cursor_snapshot(&f.p,&state)==GFX_PRESENT_OK && state.x==20 && state.y==20 && state.buttons==MOUSE_RIGHT);
    assert(gfx_cursor_show(&c,true));assert(gfx_present_cursor_update(&f.p,&c)==GFX_PRESENT_OK);present(&f);oracle(&f,&c);
    /* Scene changes under cursor: overlay must stay above and restore fresh scene. */
    struct gfx_frame frame;assert(gfx_frame_begin(&f.p,&frame)==GFX_PRESENT_OK);
    assert(gfx_present_cursor_update(&f.p,&c)==GFX_PRESENT_BUSY);
    assert(gfx_frame_region(&frame,(struct gfx_rect){0,0,40,35}));assert(gfx_fill_rect(&frame.canvas,(struct gfx_rect){0,0,40,35},0xff6a2345));
    assert(gfx_frame_end(&frame)==GFX_PRESENT_OK);struct gfx_context base;assert(gfx_context_init(&base,&f.base));assert(gfx_fill_rect(&base,(struct gfx_rect){0,0,40,35},0xff6a2345));
    present(&f);oracle(&f,&c);
    assert(gfx_cursor_style(&c,GFX_CURSOR_TEXT));assert(gfx_present_cursor_update(&f.p,&c)==GFX_PRESENT_OK);present(&f);oracle(&f,&c);
    for (enum gfx_cursor_shape shape=GFX_CURSOR_RESIZE_H;shape<GFX_CURSOR_WAIT;++shape) {
        assert(gfx_cursor_style(&c,shape));assert(gfx_present_cursor_update(&f.p,&c)==GFX_PRESENT_OK);present(&f);oracle(&f,&c);
    }
    /* A thousand moves before one present keep constant damage/memory. */
    for (unsigned int i=0;i<1000;++i) { assert(gfx_cursor_move(&c,(int32_t)(i%64),(int32_t)(i%48),i&7));assert(gfx_present_cursor_update(&f.p,&c)==GFX_PRESENT_OK); }
    struct gfx_present_stats stats;assert(gfx_present_snapshot(&f.p,&stats)==GFX_PRESENT_OK && !stats.dirty_count && stats.buffer_bytes==24576);
    present(&f);oracle(&f,&c);
    assert(gfx_cursor_style(&c,GFX_CURSOR_WAIT));assert(gfx_present_cursor_update(&f.p,&c)==GFX_PRESENT_OK);present(&f);
    assert(gfx_present_cursor_snapshot(&f.p,&c)==GFX_PRESENT_OK);oracle(&f,&c);
    f.now+=GFX_CURSOR_WAIT_NS;assert(gfx_present(&f.p,&wait)==GFX_PRESENT_OK);assert(gfx_present_cursor_snapshot(&f.p,&c)==GFX_PRESENT_OK);oracle(&f,&c);
    assert(gfx_present_query(&f.p,&wait)==GFX_PRESENT_DEFERRED && wait>0 && wait<=GFX_CURSOR_WAIT_NS);
    assert(gfx_cursor_show(&c,false));assert(gfx_present_cursor_update(&f.p,&c)==GFX_PRESENT_OK);present(&f);assert(gfx_present_query(&f.p,&wait)==GFX_PRESENT_IDLE);
    assert(gfx_cursor_move(&c,10,10,MOUSE_MIDDLE));assert(gfx_cursor_style(&c,GFX_CURSOR_ARROW));assert(gfx_cursor_show(&c,true));
    assert(gfx_present_cursor_update(&f.p,&c)==GFX_PRESENT_OK);present(&f);finish(&f); /* Destroy restores visible cursor. */
}
static void full_hd_borders(void) {
    struct fixture f={0};size_t bytes=1920*1080*4;
    uint8_t *pixels=malloc(bytes);f.clean=malloc(bytes);assert(pixels && f.clean);
    f.output=(struct gfx_surface){pixels,bytes,1920,1080,1920*4,GFX_XRGB8888};
    struct gfx_context canvas;assert(gfx_context_init(&canvas,&f.output));assert(gfx_clear(&canvas,0xff304050));memcpy(f.clean,pixels,bytes);
    const struct gfx_present_ops ops={allocate,release,clock_now,identity,NULL};
    assert(gfx_present_init(&f.p,&f.output,(struct gfx_present_config){60,GFX_QUALITY_HIGH,false,GFX_PRESENT_MAX_BYTES},&ops,&f)==GFX_PRESENT_OK);
    const int32_t points[][2]={{0,0},{1919,0},{1919,1079},{0,1079}};
    struct gfx_cursor c;assert(gfx_present_cursor_snapshot(&f.p,&c)==GFX_PRESENT_OK);
    for (enum gfx_cursor_shape shape=0;shape<GFX_CURSOR_SHAPES;++shape) {
        assert(gfx_cursor_style(&c,shape));assert(gfx_cursor_show(&c,true));
        for (unsigned int i=0;i<4;++i) {
            assert(gfx_cursor_move(&c,points[i][0],points[i][1],7));assert(gfx_present_cursor_update(&f.p,&c)==GFX_PRESENT_OK);present(&f);
            assert(gfx_present_cursor_snapshot(&f.p,&c)==GFX_PRESENT_OK && c.x==points[i][0] && c.y==points[i][1] && c.buttons==7);
        }
        assert(gfx_cursor_show(&c,false));assert(gfx_present_cursor_update(&f.p,&c)==GFX_PRESENT_OK);present(&f);
        assert(!memcmp(pixels,f.clean,bytes));
    }
    assert(gfx_present_destroy(&f.p)==GFX_PRESENT_OK && !f.live);free(pixels);free(f.clean);
}
int main(int argc,char **argv) {
    if (argc==2 && !strcmp(argv[1],"--atlas")) {
        uint8_t pixels[GFX_CURSOR_BYTES];struct gfx_surface surface={pixels,sizeof pixels,24,24,96,GFX_ARGB8888};
        for (enum gfx_cursor_shape shape=0;shape<GFX_CURSOR_SHAPES;++shape) for (unsigned int phase=0;phase<8;++phase) {
            assert(gfx_cursor_raster(shape,phase,&surface));assert(fwrite(pixels,1,sizeof pixels,stdout)==sizeof pixels);
        }
        return 0;
    }
    shapes();for (enum gfx_format format=0;format<=GFX_ABGR8888;++format) movement(format);full_hd_borders();
    struct gfx_cursor c;assert(!gfx_cursor_init(&c,0,1));assert(gfx_cursor_init(&c,1,1));assert(gfx_cursor_move(&c,INT32_MAX,INT32_MIN,7) && !c.x && !c.y);
    assert(!gfx_cursor_move(&c,0,0,8));assert(!gfx_cursor_style(&c,GFX_CURSOR_SHAPES));assert(!gfx_cursor_mouse(&c,NULL));
    puts("OK: original cursor pixels/shapes, hotspots, 4 formats, overlay order, clean scene buffers, hide/restore/buttons, borders, 1000 coalesced moves, wait deadlines and destroy cleanup.");
}
