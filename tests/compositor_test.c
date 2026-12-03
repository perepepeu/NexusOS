#include <compositor.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static size_t live,allocations,fail_at;
static void *allocate(void *ctx,size_t n) { (void)ctx;if (++allocations==fail_at) return NULL;size_t *p=malloc(n+16);assert(p);*p=n;live+=n;return (uint8_t *)p+16; }
static void release(void *ctx,void *ptr,size_t n) { (void)ctx;size_t *p=(void *)((uint8_t *)ptr-16);assert(*p==n && live>=n);live-=n;free(p); }
static struct surface_pool pool;
static bool hold(void *ctx,uint64_t h,uint64_t window,uint64_t owner,struct surface_ref *ref) {
    struct surface_pool *p=ctx;const struct surface_object *s=surface_info(p,h);return s && s->owner==owner && s->window==window && surface_hold(p,h,1,ref);
}
static bool drop(void *ctx,struct surface_ref *r) { return surface_drop(ctx,r); }
static bool acquire_view(void *ctx,const struct surface_ref *r,struct surface_view *v) { return surface_acquire(ctx,r,v); }
static bool release_view(void *ctx,struct surface_view *v) { return surface_release(ctx,v); }
static uint64_t fake_now=1000000000;
static uint64_t now(void *ctx) { (void)ctx;return fake_now; }
static uint64_t identity(void *ctx) { (void)ctx;return 1; }
static bool background(void *ctx,struct gfx_context *c) { assert(ctx==&pool);return gfx_clear(c,0xff121416); }
static uint8_t output[320*240*4+2],scratch[320*240*4];
static struct compositor compositor;
static uint64_t make_surface(uint64_t owner,uint64_t window,uint32_t color) {
    int64_t h=surface_create(&pool,owner,window,4,4);assert(h>0);uint32_t pixels[16];for (unsigned int i=0;i<16;++i) pixels[i]=color;
    assert(!surface_write(&pool,owner,(uint64_t)h,0,pixels,sizeof pixels));assert(surface_commit(&pool,owner,(uint64_t)h)==1);return (uint64_t)h;
}
static void render(struct gfx_presenter *p) {
    fake_now+=40000000;
    struct gfx_frame f;assert(gfx_frame_begin(p,&f)==GFX_PRESENT_OK);f.profile.shadow_blur=0;
    assert(comp_render(&compositor,&f,NULL,NULL));assert(gfx_frame_end(&f)==GFX_PRESENT_OK);uint64_t wait;enum gfx_present_result r=gfx_present(p,&wait);assert(r==GFX_PRESENT_OK || r==GFX_PRESENT_IDLE);
}
int main(void) {
    struct animation a;struct anim_pose from={{10,20,160,100},0},to={{30,40,320,200},255};
    assert(anim_start(&a,ANIM_OPEN,from,to,100,1000,ANIM_LINEAR));struct anim_pose pose=anim_sample(&a,500000100);
    assert(pose.rect.x==20 && pose.rect.y==30 && pose.rect.width==240 && pose.opacity==127);
    assert(anim_sample(&a,50).rect.x==20);assert(anim_sample(&a,1000000100).opacity==255 && !a.active);
    assert(anim_start(&a,ANIM_CLOSE,to,from,UINT64_MAX-100,0,ANIM_SMOOTH) && !a.active && anim_sample(&a,0).opacity==0);
    assert(!anim_start(&a,ANIM_OPEN,from,to,0,5001,ANIM_SMOOTH));
    for (int curve=0;curve<4;++curve) { uint32_t last=0;for (uint32_t p=0;p<=65536;p+=256) { uint32_t q=anim_ease(p,(enum anim_curve)curve);assert(q>=last && q<=65536);last=q; }assert(last==65536); }
    struct gfx_rect full={40,40,160,100},icons[]={{80,200,24,24},{80,0,24,24},{220,70,24,24},{0,70,24,24}};
    for (unsigned int direction=0;direction<4;++direction) for (uint32_t p=0;p<=65536;p+=8192) {
        int64_t last=INT64_MIN;for (uint32_t v=0;v<=65536;v+=1024) {
            int64_t primary,cross,span;assert(anim_mesh(&full,&icons[direction],p,v,direction>=2,&primary,&cross,&span));assert(primary>=last && span>0);last=primary;
        }
    }
    assert(surfaces_init(&pool,(struct surface_memory){allocate,release},NULL));
    uint64_t s=make_surface(11,1,0xffff0000);struct surface_ref ref={0};struct surface_view view={0};assert(surface_hold(&pool,s,1,&ref) && surface_acquire(&pool,&ref,&view));
    uint32_t pixels[16];for (unsigned int i=0;i<16;++i) pixels[i]=0xff00ff00;
    assert(surface_write(&pool,22,s,0,pixels,64)==-13);assert(!surface_write(&pool,11,s,0,pixels,64));assert(surface_commit(&pool,11,s)==-16);
    surfaces_reap(&pool,11);assert(!surfaces_collect(&pool));assert(view.surface.pixels[2]==255 && !view.surface.pixels[1]);
    assert(surface_drop(&pool,&ref) && !surfaces_collect(&pool));assert(surface_release(&pool,&view));assert(surfaces_collect(&pool)==1 && !live);
    assert(!surface_hold(&pool,s,1,&ref));fail_at=allocations+2;assert(surface_create(&pool,11,1,4,4)==-12 && !live);fail_at=0;
    s=make_surface(11,1,0xffff0000);assert(surface_hold(&pool,s,7,&ref) && surface_acquire(&pool,&ref,&view));surfaces_reap(&pool,11);surfaces_reap(&pool,7);assert(surfaces_collect(&pool)==1 && !surface_release(&pool,&view) && !surface_drop(&pool,&ref));
    assert(surface_create(&pool,11,1,1920,1080)>0);
    assert(surface_create(&pool,11,1,1920,1080)==-28);
    assert(surface_create(&pool,22,2,1920,1080)>0);
    assert(surface_create(&pool,33,3,1000,1000)==-28);
    surfaces_reap(&pool,11);surfaces_reap(&pool,22);assert(surfaces_collect(&pool)==2 && !live);
    for (unsigned int i=0;i<SURFACE_MAX;++i) assert(surface_create(&pool,11,1,4,4)>0);
    assert(surface_create(&pool,11,1,4,4)==-28);surfaces_reap(&pool,11);assert(surfaces_collect(&pool)==SURFACE_MAX && !live);
    struct gfx_surface out={output+1,sizeof output-2,320,240,1280,GFX_ARGB8888};memset(output,0,sizeof output);output[0]=output[sizeof output-1]=0xa5;
    struct gfx_presenter presenter={0};const struct gfx_present_ops ops={allocate,release,now,identity,NULL};
    assert(gfx_present_init(&presenter,&out,(struct gfx_present_config){30,GFX_QUALITY_HIGH,false,16*1024*1024},&ops,NULL)==GFX_PRESENT_OK);
    const struct comp_surfaces surface_ops={hold,drop,acquire_view,release_view};
    assert(comp_init(&compositor,320,240,scratch,sizeof scratch,surface_ops,&pool,(struct comp_config){false,false,300,ANIM_SMOOTH,COMP_GENIE}));
    struct window_manager wm;assert(wm_init(&wm,(struct gfx_rect){0,0,320,200}));assert(wm_create(&wm,1,11,11,(struct gfx_rect){0,0,160,100},GFX_ICON_FILE,"A",1));assert(wm_create(&wm,2,22,22,(struct gfx_rect){80,60,160,100},GFX_ICON_TERMINAL,"B",1));
    assert(comp_sync(&compositor,&wm,0));uint64_t red=make_surface(11,1,0xffff0000),blue=make_surface(22,2,0x800000ff);
    assert(!comp_bind(&compositor,1,blue,0));assert(comp_bind(&compositor,1,red,0) && comp_bind(&compositor,2,blue,0));render(&presenter);
    uint32_t color;assert(gfx_get_pixel(&out,20,40,&color) && color==0xffff0000);assert(gfx_get_pixel(&out,100,95,&color) && color==0xff7f0080);
    comp_background(&compositor,background,&pool);render(&presenter);assert(gfx_get_pixel(&out,300,230,&color) && color==0xff121416);assert(gfx_get_pixel(&out,100,95,&color) && color==0xff7f0080);
    comp_background(&compositor,NULL,NULL);render(&presenter);
    struct window_manager clipped=wm;clipped.windows[0].rect.x=-80;
    assert(comp_sync(&compositor,&clipped,0));render(&presenter);
    assert(gfx_get_pixel(&out,0,40,&color) && color==0xffff0000);
    assert(comp_sync(&compositor,&wm,0));render(&presenter);
    struct window_manager covered=wm;covered.windows[0].rect=(struct gfx_rect){40,40,160,100};covered.windows[1].rect=(struct gfx_rect){0,0,300,200};
    uint64_t green=make_surface(22,2,0xff00ff00);
    assert(comp_sync(&compositor,&covered,0) && comp_bind(&compositor,2,green,0));render(&presenter);
    assert(compositor.stats.occluded && gfx_get_pixel(&out,100,95,&color) && color==0xff00ff00);
    assert(comp_bind(&compositor,2,blue,0) && !surface_retire(&pool,22,green) && surfaces_collect(&pool)==1);
    assert(comp_sync(&compositor,&wm,0));render(&presenter);
    uint64_t frames=compositor.stats.frames;assert(!comp_tick(&compositor,100) && compositor.stats.frames==frames);
    assert(comp_configure(&compositor,(struct comp_config){true,false,1000,ANIM_SMOOTH,COMP_GENIE},100));
    assert(wm_apply(&wm,11,1,WM_MINIMIZE,0,0) && wm_apply(&wm,22,2,WM_MINIMIZE,0,0));assert(comp_sync(&compositor,&wm,100));
    assert(comp_dock(&compositor,1,(struct gfx_rect){8,208,24,24},100) && comp_dock(&compositor,2,(struct gfx_rect){48,208,24,24},100));
    assert(comp_tick(&compositor,500000100) && compositor.stats.active==2 && compositor.stats.peak>=2);render(&presenter);
    uint32_t collapse=comp_find(&compositor,1)->collapse;assert(collapse>0 && collapse<65536);
    assert(wm_apply(&wm,11,1,WM_RESTORE,0,0));assert(comp_sync(&compositor,&wm,500000100));assert(comp_find(&compositor,1)->collapse==collapse);
    assert(comp_tick(&compositor,1500000100));assert(!comp_find(&compositor,1)->animation.active && comp_find(&compositor,2)->hidden);render(&presenter);
    /* Disabling an in-flight restore resolves visibility and releases its view. */
    assert(wm_apply(&wm,22,2,WM_RESTORE,0,0) && comp_sync(&compositor,&wm,1500000100));
    assert(comp_find(&compositor,2)->pinned.token);
    assert(comp_configure(&compositor,(struct comp_config){false,false,1000,ANIM_SMOOTH,COMP_GENIE},1550000100));
    assert(!comp_find(&compositor,2)->pinned.token && !comp_find(&compositor,2)->hidden);
    assert(comp_configure(&compositor,(struct comp_config){true,false,1000,ANIM_SMOOTH,COMP_GENIE},1550000100));
    assert(wm_apply(&wm,22,2,WM_MINIMIZE,0,0) && comp_sync(&compositor,&wm,1550000100));
    assert(comp_dock(&compositor,2,(struct gfx_rect){200,208,24,24},1560000100));
    assert(comp_find(&compositor,2)->simple);comp_cancel(&compositor,2);
    assert(!comp_find(&compositor,2)->pinned.token && comp_find(&compositor,2)->hidden);
    /* Dead app keeps immutable front alive during closing; only final animation
     * release makes it collectible. */
    surfaces_reap(&pool,11);wm_reap(&wm,11);assert(comp_sync(&compositor,&wm,1600000000));assert(!surfaces_collect(&pool));
    assert(comp_tick(&compositor,2600000000));assert(!comp_find(&compositor,1) && surfaces_collect(&pool)==1);
    assert(comp_configure(&compositor,(struct comp_config){true,true,1000,ANIM_SMOOTH,COMP_GENIE},2600000000));
    for (unsigned int i=0;i<6;++i) comp_feedback(&compositor,100000000);
    assert(compositor.effective==COMP_INSTANT && compositor.stats.quality_reductions==2);
    comp_destroy(&compositor);surfaces_reap(&pool,22);assert(surfaces_collect(&pool)==1);assert(gfx_present_destroy(&presenter)==GFX_PRESENT_OK && !pool.bytes && !live);
    assert(output[0]==0xa5 && output[sizeof output-1]==0xa5);
    puts("OK: immutable surface ownership/leases/OOM/death, exact alpha overlap pixels, time/curves/Genie in four directions, simultaneous/reversed animations, dirty idle, fallback and post-animation collection.");
}
