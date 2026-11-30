#include <graphics_present.h>
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static _Thread_local uint64_t identity=1;
struct clock { uint64_t now,step;size_t bytes,peak;unsigned int calls,fail_at,notices; };
static void *allocate(void *context,size_t bytes) {
    struct clock *c=context;if (++c->calls==c->fail_at) return NULL;
    unsigned char *p=malloc(bytes+2);assert(p);memset(p,0xa5,bytes+2);c->bytes+=bytes;if (c->bytes>c->peak) c->peak=c->bytes;return p+1;
}
static void release(void *context,void *memory,size_t bytes) {
    struct clock *c=context;unsigned char *p=memory;assert(p[-1]==0xa5 && p[bytes]==0xa5);assert(c->bytes>=bytes);c->bytes-=bytes;free(p-1);
}
static uint64_t now(void *context) { struct clock *c=context;uint64_t t=c->now;c->now+=c->step;return t; }
static uint64_t current(void *context) { (void)context;return identity; }
static void notify(void *context) { struct clock *c=context;++c->notices; }
static const struct gfx_present_ops ops={allocate,release,now,current,notify};
struct fixture { unsigned char pixels[32*128*4];struct gfx_surface output;struct gfx_presenter p;struct clock clock; };
static void init(struct fixture *f,size_t w,size_t h) {
    memset(f,0,sizeof *f);memset(f->pixels,0xa5,sizeof f->pixels);
    f->output=(struct gfx_surface){f->pixels,w*h*4+13*h,w,h,w*4+13,GFX_XRGB8888};
    struct gfx_context c;assert(gfx_context_init(&c,&f->output));assert(gfx_clear(&c,0xff102030));
    assert(gfx_present_init(&f->p,&f->output,(struct gfx_present_config){25,GFX_QUALITY_HIGH,true,GFX_PRESENT_MAX_BYTES},&ops,&f->clock)==GFX_PRESENT_OK);
}
static uint32_t pixel(struct fixture *f,int x,int y) { uint32_t out;assert(gfx_get_pixel(&f->output,x,y,&out));return out; }
static void guards(struct fixture *f) {
    for (size_t y=0;y<f->output.height;++y) for (size_t x=f->output.width*4;x<f->output.pitch;++x) assert(f->pixels[y*f->output.pitch+x]==0xa5);
}
static void finish(struct fixture *f) { guards(f);assert(gfx_present_destroy(&f->p)==GFX_PRESENT_OK);assert(!f->clock.bytes); }
static void draw(struct fixture *f,struct gfx_rect r,uint32_t color) {
    struct gfx_frame frame;assert(gfx_frame_begin(&f->p,&frame)==GFX_PRESENT_OK);
    assert(gfx_frame_region(&frame,r));assert(gfx_fill_rect(&frame.canvas,(struct gfx_rect){0,0,128,32},color));assert(gfx_frame_end(&frame)==GFX_PRESENT_OK);
}
static void buffers_and_fps(void) {
    struct fixture f;init(&f,8,6);uint64_t wait=9;
    assert(f.clock.bytes==8*6*8);assert(gfx_present(&f.p,&wait)==GFX_PRESENT_IDLE && !wait);
    draw(&f,(struct gfx_rect){1,1,2,2},0xffff0000);assert(pixel(&f,1,1)==0xff102030);
    assert(gfx_present(&f.p,&wait)==GFX_PRESENT_OK);assert(pixel(&f,1,1)==0xffff0000);
    draw(&f,(struct gfx_rect){6,4,1,1},0xff00ff00);
    assert(gfx_present(&f.p,&wait)==GFX_PRESENT_DEFERRED && wait==40000000);
    assert(pixel(&f,6,4)==0xff102030 && pixel(&f,1,1)==0xffff0000);
    draw(&f,(struct gfx_rect){0,0,1,1},0xff0000ff);f.clock.now=40000000;
    assert(gfx_present(&f.p,&wait)==GFX_PRESENT_OK);assert(pixel(&f,6,4)==0xff00ff00 && pixel(&f,1,1)==0xffff0000 && pixel(&f,0,0)==0xff0000ff);
    struct gfx_present_stats s;assert(gfx_present_snapshot(&f.p,&s)==GFX_PRESENT_OK);
    assert(s.frames==2 && s.commits==3 && s.copied_pixels==6 && s.deferred_calls==1 && s.idle_calls==1 && s.buffer_bytes==384);
    assert(gfx_present(&f.p,&wait)==GFX_PRESENT_IDLE);finish(&f);
}
static void grouping_and_abort(void) {
    struct fixture f;init(&f,128,16);struct gfx_frame frame;
    assert(gfx_frame_begin(&f.p,&frame)==GFX_PRESENT_OK);
    assert(gfx_frame_region(&frame,(struct gfx_rect){0,0,1,1}));assert(gfx_put_pixel(&frame.canvas,0,0,0xffffffff));
    assert(gfx_frame_region(&frame,(struct gfx_rect){4,0,1,1}));assert(gfx_put_pixel(&frame.canvas,4,0,0xffffffff));
    assert(gfx_frame_region(&frame,(struct gfx_rect){1,0,3,1}));assert(gfx_frame_end(&frame)==GFX_PRESENT_OK);
    struct gfx_present_stats s;assert(gfx_present_snapshot(&f.p,&s)==GFX_PRESENT_OK && s.dirty_count==1 && s.merges==2);
    uint64_t wait;assert(gfx_present(&f.p,&wait)==GFX_PRESENT_OK);assert(pixel(&f,0,0)==0xffffffff && pixel(&f,2,0)==0xff102030);
    draw(&f,(struct gfx_rect){0,0,1,1},0xff000000);
    assert(gfx_frame_begin(&f.p,&frame)==GFX_PRESENT_OK);assert(gfx_frame_region(&frame,(struct gfx_rect){4,0,1,1}));
    assert(gfx_put_pixel(&frame.canvas,4,0,0xff000000));assert(gfx_frame_abort(&frame)==GFX_PRESENT_OK);
    assert(gfx_present(&f.p,&wait)==GFX_PRESENT_IDLE);assert(pixel(&f,0,0)==0xffffffff);
    draw(&f,(struct gfx_rect){8,0,1,1},0xff123456);f.clock.now=40000000;assert(gfx_present(&f.p,&wait)==GFX_PRESENT_OK);
    assert(pixel(&f,0,0)==0xffffffff && pixel(&f,4,0)==0xffffffff);
    assert(gfx_frame_begin(&f.p,&frame)==GFX_PRESENT_OK);
    for (int i=0;i<33;++i) assert(gfx_frame_region(&frame,(struct gfx_rect){i*3,8,1,1}));
    assert(gfx_frame_end(&frame)==GFX_PRESENT_OK);assert(gfx_present_snapshot(&f.p,&s)==GFX_PRESENT_OK && s.dirty_count==1);
    assert(f.p.state.dirty[0].width==128 && f.p.state.dirty[0].height==16);
    finish(&f);
}
struct contention { struct gfx_presenter *p;struct gfx_frame frame; };
static void *contend(void *arg) {
    struct contention *c=arg;identity=2;struct gfx_frame other;uint64_t wait;
    assert(gfx_frame_begin(c->p,&other)==GFX_PRESENT_BUSY);assert(gfx_present(c->p,&wait)==GFX_PRESENT_BUSY);
    assert(gfx_frame_end(&c->frame)==GFX_PRESENT_INVALID);
    assert(gfx_present_destroy(c->p)==GFX_PRESENT_BUSY);return NULL;
}
static void synchronization(void) {
    struct fixture f;init(&f,4,4);struct contention c={.p=&f.p};assert(gfx_frame_begin(&f.p,&c.frame)==GFX_PRESENT_OK);
    assert(gfx_present_configure(&f.p,20,GFX_QUALITY_LOW,false)==GFX_PRESENT_BUSY);
    pthread_t thread;assert(!pthread_create(&thread,NULL,contend,&c));assert(!pthread_join(thread,NULL));
    struct gfx_frame stale=c.frame;assert(gfx_frame_region(&c.frame,(struct gfx_rect){-1,-1,2,2}));
    assert(gfx_clear(&c.frame.canvas,0xffffffff));assert(gfx_frame_end(&c.frame)==GFX_PRESENT_OK);
    struct gfx_frame next;assert(gfx_frame_begin(&f.p,&next)==GFX_PRESENT_OK);
    assert(gfx_frame_end(&stale)==GFX_PRESENT_INVALID);assert(gfx_frame_abort(&next)==GFX_PRESENT_OK);
    identity=0;assert(gfx_present_query(&f.p,&(uint64_t){0})==GFX_PRESENT_INVALID);identity=1;finish(&f);
}
static void timing_and_quality(void) {
    struct fixture f;init(&f,8,6);struct gfx_frame frame;
    assert(gfx_frame_begin(&f.p,&frame)==GFX_PRESENT_OK && frame.profile.antialias);
    assert(gfx_frame_region(&frame,(struct gfx_rect){0,0,4,4}));f.clock.now=12000000;assert(gfx_frame_end(&frame)==GFX_PRESENT_OK);
    f.clock.step=5000000;uint64_t wait;assert(gfx_present(&f.p,&wait)==GFX_PRESENT_OK);f.clock.step=0;
    struct gfx_present_stats s;assert(gfx_present_snapshot(&f.p,&s)==GFX_PRESENT_OK && s.render_ns==12000000 && s.present_ns==5000000 && s.frame_ns==17000000 && s.frame_max_ns==17000000);
    for (int i=0;i<6;++i) {
        f.clock.now+=200000000;assert(gfx_frame_begin(&f.p,&frame)==GFX_PRESENT_OK);assert(gfx_frame_region(&frame,(struct gfx_rect){0,0,1,1}));
        f.clock.now+=100000000;assert(gfx_frame_end(&frame)==GFX_PRESENT_OK);assert(gfx_present(&f.p,&wait)==GFX_PRESENT_OK);
        assert(gfx_present_snapshot(&f.p,&s)==GFX_PRESENT_OK);if (i==2) assert(s.quality==GFX_QUALITY_MEDIUM && s.effective_fps==20);
    }
    assert(s.quality==GFX_QUALITY_LOW && s.effective_fps==10);
    assert(gfx_frame_begin(&f.p,&frame)==GFX_PRESENT_OK && !frame.profile.antialias && !frame.profile.transparency && !frame.profile.shadow_blur);
    assert(gfx_frame_region(&frame,(struct gfx_rect){0,0,4,4}));assert(gfx_clear(&frame.canvas,0xff000000));
    assert(gfx_round_rect(&frame.canvas,(struct gfx_rect){0,0,4,4},2,0xffffffff,true,frame.profile.antialias));
    assert(gfx_frame_end(&frame)==GFX_PRESENT_OK);f.clock.now+=100000000;assert(gfx_present(&f.p,&wait)==GFX_PRESENT_OK);
    assert(pixel(&f,0,0)==0xff000000 && pixel(&f,1,0)==0xffffffff);
    assert(!gfx_frame_region(&frame,(struct gfx_rect){0,0,1,1}));
    assert(gfx_present_configure(&f.p,61,GFX_QUALITY_HIGH,true)==GFX_PRESENT_INVALID);
    assert(gfx_present_configure(&f.p,0,GFX_QUALITY_HIGH,true)==GFX_PRESENT_INVALID);
    assert(gfx_present_configure(&f.p,30,GFX_QUALITY_HIGH,false)==GFX_PRESENT_OK);
    draw(&f,(struct gfx_rect){0,0,1,1},0xffffffff);f.clock.now=UINT64_MAX;
    assert(gfx_present(&f.p,&wait)==GFX_PRESENT_CLOCK && pixel(&f,0,0)==0xff000000);finish(&f);
}
static void allocation_failure_and_lifetime(void) {
    struct fixture f;init(&f,4,4);assert(gfx_present_destroy(&f.p)==GFX_PRESENT_OK);
    const struct gfx_present_config cfg={30,GFX_QUALITY_HIGH,true,GFX_PRESENT_MAX_BYTES};
    for (unsigned int i=1;i<=2;++i) {
        f.clock.calls=0;f.clock.fail_at=i;
        assert(gfx_present_init(&f.p,&f.output,cfg,&ops,&f.clock)==GFX_PRESENT_MEMORY && !f.clock.bytes);
    }
    f.clock.fail_at=0;
    assert(gfx_present_init(&f.p,&f.output,(struct gfx_present_config){30,GFX_QUALITY_HIGH,true,127},&ops,&f.clock)==GFX_PRESENT_MEMORY);
    for (unsigned int n=0;n<100;++n) {
        assert(gfx_present_init(&f.p,&f.output,cfg,&ops,&f.clock)==GFX_PRESENT_OK);
        draw(&f,(struct gfx_rect){INT32_MIN,INT32_MAX,8192,8192},0xffffffff);
        assert(gfx_present_destroy(&f.p)==GFX_PRESENT_OK && !f.clock.bytes);
    }
    assert(gfx_present_destroy(&f.p)==GFX_PRESENT_INVALID);guards(&f);
}
int main(void) {
    buffers_and_fps();grouping_and_abort();synchronization();timing_and_quality();allocation_failure_and_lifetime();
    puts("OK: double buffers, exact dirty pixels, transitive merging/overflow, coherent swaps/abort, FPS/deadlines, task contention, timings/quality and allocation rollback/100 lifecycles.");
}
