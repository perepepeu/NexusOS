#include <graphics_present_kernel.h>
#include <renderer.h>
#include <video.h>
#include <hal/time.h>
#include <hal/page.h>
#include <process_resources.h>
#include <vmm.h>
#include <pmm.h>
#include <heap.h>
#include <runtime.h>
#include <panic.h>
#include <log.h>

struct producer_job { struct gfx_present_kernel *presenter;uint64_t waiter; };
static void producer(void *argument) {
    struct producer_job *job=argument;struct gfx_present_kernel *k=job->presenter;process_sleep(3);
    struct thread_info threads[THREAD_MAX];size_t count=thread_snapshot(threads,THREAD_MAX);bool blocked=false;
    for (size_t i=0;i<count;++i) if (threads[i].tid==job->waiter) blocked=threads[i].state==PROCESS_BLOCKED && threads[i].blocked_on==PROCESS_BLOCK_EVENT;
    KASSERT(blocked);
    struct gfx_frame f;KASSERT(gfx_frame_begin(&k->presenter,&f)==GFX_PRESENT_OK);
    KASSERT(gfx_frame_region(&f,(struct gfx_rect){3,3,1,1}));
    KASSERT(gfx_put_pixel(&f.canvas,3,3,0xff80b8d9));KASSERT(gfx_frame_end(&f)==GFX_PRESENT_OK);
}
static void present_wait(struct gfx_present_kernel *k) {
    uint64_t wait=0;enum gfx_present_result r=gfx_present(&k->presenter,&wait);
    if (r==GFX_PRESENT_DEFERRED) { KASSERT(gfx_present_kernel_wait(k)==GFX_PRESENT_OK);r=gfx_present(&k->presenter,&wait); }
    KASSERT(r==GFX_PRESENT_OK);
}
void graphics_present_selftest(const struct video_mode *mode) {
    KASSERT(mode && mode->surface.width>=64 && mode->surface.height>=48);
    struct gfx_surface display;KASSERT(gfx_surface_from_text(&display,&mode->surface));
    /* Dedicated boot test, before terminal/apps start: temporarily own a 64x48
     * viewport. No console writes until its exact contents are restored. */
    display.width=64;display.height=48;
    struct pmm_stats before,after;pmm_get_stats(&before);
    struct heap_stats heap_before,heap_after;heap_get_stats(&heap_before);
    size_t resources=process_resource_count(process_current_pid());
    uint8_t *saved=process_map_pages(3,VMM_WRITE);KASSERT(saved);
    for (size_t y=0;y<48;++y) memcpy(saved+y*64*4,display.pixels+y*display.pitch,64*4);
    struct gfx_present_kernel k={0};KASSERT(gfx_present_kernel_init(&k,&display,30)==GFX_PRESENT_OK);
    KASSERT(gfx_present_kernel_init(&k,&display,30)==GFX_PRESENT_INVALID);
    struct gfx_frame f;KASSERT(gfx_frame_begin(&k.presenter,&f)==GFX_PRESENT_OK);
    KASSERT(gfx_frame_region(&f,(struct gfx_rect){0,0,64,48}));KASSERT(gfx_clear(&f.canvas,0xff101216));
    for (unsigned int i=0;i<16;++i) KASSERT(gfx_ellipse(&f.canvas,(struct gfx_rect){0,0,64,48},0xff727983,true,f.profile.antialias));
    KASSERT(gfx_frame_end(&f)==GFX_PRESENT_OK);present_wait(&k);
    /* Two simultaneous leases are rejected, not spun on. */
    KASSERT(gfx_frame_begin(&k.presenter,&f)==GFX_PRESENT_OK);struct gfx_frame other;
    KASSERT(gfx_frame_begin(&k.presenter,&other)==GFX_PRESENT_BUSY);
    KASSERT(gfx_frame_region(&f,(struct gfx_rect){0,0,1,1}));KASSERT(gfx_put_pixel(&f.canvas,0,0,0xffe8ebef));
    KASSERT(gfx_frame_end(&f)==GFX_PRESENT_OK);present_wait(&k);
    uint64_t wait=0;KASSERT(gfx_present(&k.presenter,&wait)==GFX_PRESENT_IDLE);
    struct producer_job job={&k,thread_current_tid()};
    uint64_t tid=thread_create("gfx-producer",producer,&job);KASSERT(tid);
    KASSERT(gfx_present_kernel_wait(&k)==GFX_PRESENT_OK); /* Idle consumer blocks until commit. */
    int status=-1;KASSERT(thread_join(tid,&status) && status==0);present_wait(&k);
    uint32_t color=0;KASSERT(gfx_get_pixel(&display,3,3,&color) && color==0xff80b8d9);
    /* Notification preceding wait must return without blocking. */
    struct process_event early={0};uint64_t sequence=process_event_sequence(&early);
    process_event_notify(&early);KASSERT(process_event_wait(&early,sequence));
    struct gfx_present_stats stats;KASSERT(gfx_present_snapshot(&k.presenter,&stats)==GFX_PRESENT_OK);
    KASSERT(stats.frames==3 && stats.copied_pixels==64*48+2 && stats.buffer_bytes==2*64*48*4);
    KASSERT(gfx_present_kernel_destroy(&k)==GFX_PRESENT_OK);
    for (unsigned int repeat=0;repeat<8;++repeat) {
        KASSERT(gfx_present_kernel_init(&k,&display,30)==GFX_PRESENT_OK);
        KASSERT(gfx_present_kernel_destroy(&k)==GFX_PRESENT_OK);
    }
    for (size_t y=0;y<48;++y) {
        memcpy(display.pixels+y*display.pitch,saved+y*64*4,64*4);
        KASSERT(!memcmp(display.pixels+y*display.pitch,saved+y*64*4,64*4));
    }
    KASSERT(process_resource_release(saved));pmm_get_stats(&after);heap_get_stats(&heap_after);
    KASSERT(before.allocated_pages==after.allocated_pages && before.free_pages==after.free_pages);
    KASSERT(heap_before.requested_bytes==heap_after.requested_bytes && heap_before.mapped_bytes==heap_after.mapped_bytes);
    KASSERT(process_resource_count(process_current_pid())==resources);
    log_info("test","Graphics present: frames=%llu copied=%llu buffer_bytes=%llu render_ns=%llu present_ns=%llu frame_ns=%llu frame_max_ns=%llu",
        (unsigned long long)stats.frames,(unsigned long long)stats.copied_pixels,(unsigned long long)stats.buffer_bytes,
        (unsigned long long)stats.render_max_ns,(unsigned long long)stats.present_max_ns,(unsigned long long)stats.frame_ns,(unsigned long long)stats.frame_max_ns);
    log_info("test","Graphics present: PMM=%llu->%llu heap=%llu->%llu; event sleep/wake, early signal, FPS and 9 lifecycles OK.",
        (unsigned long long)before.allocated_pages,(unsigned long long)after.allocated_pages,
        (unsigned long long)heap_before.requested_bytes,(unsigned long long)heap_after.requested_bytes);
}
