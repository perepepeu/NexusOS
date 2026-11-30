#include <graphics_present_kernel.h>
#include <hal/interrupts.h>
#include <hal/time.h>
#include <hal/page.h>
#include <pmm.h>
#include <vmm.h>
#include <process_resources.h>
#include <panic.h>

static void *allocate(void *context,size_t bytes) {
    (void)context;
    return process_map_pages((bytes+HAL_PAGE_SIZE-1)/HAL_PAGE_SIZE,VMM_WRITE);
}
static void release(void *context,void *memory,size_t bytes) {
    (void)context;(void)bytes;KASSERT(process_resource_release(memory));
}
static uint64_t now(void *context) { (void)context;return hal_time_monotonic_ns(); }
static uint64_t identity(void *context) {
    struct gfx_present_kernel *k=context;
    return process_current_pid()==k->owner ? thread_current_tid():0;
}
static void changed(void *context) { struct gfx_present_kernel *k=context;process_event_notify(&k->changed); }
enum gfx_present_result gfx_present_kernel_init(struct gfx_present_kernel *k,const struct gfx_surface *output,unsigned int rate) {
    if (!k || !hal_interrupts_enabled() || !rate || rate>30) return GFX_PRESENT_INVALID;
    if (k->owner) return GFX_PRESENT_INVALID;
    struct pmm_stats pages;pmm_get_stats(&pages);
    if (!gfx_surface_valid(output) || !pages.ready) return GFX_PRESENT_INVALID;
    uint64_t count=(output->width*output->height*4+HAL_PAGE_SIZE-1)/HAL_PAGE_SIZE;
    if (pages.free_pages<8192 || count*2>pages.free_pages-8192) return GFX_PRESENT_MEMORY;
    const struct gfx_present_ops ops={allocate,release,now,identity,changed};
    k->owner=process_current_pid();
    enum gfx_present_result r=gfx_present_init(&k->presenter,output,(struct gfx_present_config){rate,GFX_QUALITY_HIGH,true,GFX_PRESENT_MAX_BYTES},&ops,k);
    if (r!=GFX_PRESENT_OK) k->owner=0;
    return r;
}
enum gfx_present_result gfx_present_kernel_destroy(struct gfx_present_kernel *k) {
    if (!k || !hal_interrupts_enabled() || process_current_pid()!=k->owner) return GFX_PRESENT_INVALID;
    enum gfx_present_result r=gfx_present_destroy(&k->presenter);
    if (r==GFX_PRESENT_OK) k->owner=0;
    return r;
}
enum gfx_present_result gfx_present_kernel_wait(struct gfx_present_kernel *k) {
    if (!k || !hal_interrupts_enabled() || process_current_pid()!=k->owner) return GFX_PRESENT_INVALID;
    uint64_t sequence=process_event_sequence(&k->changed),delay=0;
    enum gfx_present_result r=gfx_present_query(&k->presenter,&delay);
    if (r==GFX_PRESENT_IDLE) return process_event_wait(&k->changed,sequence) ? GFX_PRESENT_OK:GFX_PRESENT_INVALID;
    if (r==GFX_PRESENT_DEFERRED) {
        uint64_t quantum=1000000000ull/HAL_TIME_HZ,ticks=delay/quantum+(delay%quantum!=0);
        process_sleep(ticks);return GFX_PRESENT_OK;
    }
    return r;
}
