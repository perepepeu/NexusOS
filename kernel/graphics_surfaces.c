#include <graphics_surfaces.h>
#include <surfaces.h>
#include <compositor.h>
#include <gui_surface_abi.h>
#include <gui_ipc.h>
#include <process.h>
#include <process_resources.h>
#include <hal/interrupts.h>
#include <hal/page.h>
#include <pmm.h>
#include <vmm.h>
#include <runtime.h>
#include <panic.h>
enum { ARENA_PAGES=8192 };
static uint8_t used[ARENA_PAGES];static struct surface_pool pool;static bool ready;
static uint64_t base(void) { struct vmm_stats v;vmm_get_stats(&v);return v.window_base+(4ull<<30); }
/* Called with preemption disabled, IRQs enabled. Private service pages have
 * no client resource entry or user alias, so a dead owner cannot free a front. */
static void release_pages(void *ctx,void *ptr,size_t bytes) {
    (void)ctx;size_t start=((uintptr_t)ptr-base())/HAL_PAGE_SIZE,count=(bytes+HAL_PAGE_SIZE-1)/HAL_PAGE_SIZE;
    KASSERT(start<ARENA_PAGES && count<=ARENA_PAGES-start);
    for (size_t i=0;i<count;++i) { uint64_t physical;KASSERT(hal_memory_unmap((uintptr_t)ptr+i*HAL_PAGE_SIZE,&physical)==HAL_MEMORY_OK);KASSERT(pmm_free_page(physical)==PMM_OK);used[start+i]=0; }
}
static void *allocate_pages(void *ctx,size_t bytes) {
    (void)ctx;size_t count=(bytes+HAL_PAGE_SIZE-1)/HAL_PAGE_SIZE,run=0;
    struct pmm_stats pmm;pmm_get_stats(&pmm);struct vmm_stats v;vmm_get_stats(&v);
    if (!count || count>ARENA_PAGES || !pmm.ready || !v.ready || v.window_size<(4ull<<30)+ARENA_PAGES*HAL_PAGE_SIZE || pmm.free_pages<8192+count) return NULL;
    for (size_t i=0;i<ARENA_PAGES;++i) {
        run=used[i] ? 0:run+1;if (run<count) continue;size_t start=i+1-count,mapped=0;uintptr_t address=base()+start*HAL_PAGE_SIZE;
        for (;mapped<count;++mapped) { uint64_t physical;if (hal_memory_alloc(address+mapped*HAL_PAGE_SIZE,HAL_MEMORY_READ|HAL_MEMORY_WRITE,&physical)!=HAL_MEMORY_OK) break;used[start+mapped]=1; }
        if (mapped!=count) { if (mapped) release_pages(NULL,(void *)address,mapped*HAL_PAGE_SIZE);return NULL; }
        return (void *)address;
    }
    return NULL;
}
static bool initialize(void) { if (!ready) ready=surfaces_init(&pool,(struct surface_memory){allocate_pages,release_pages},NULL);return ready; }
void graphics_surfaces_reap(uint64_t owner) { if (ready) surfaces_reap(&pool,owner); }
void graphics_surfaces_retire_owner(uint64_t owner) { if (ready && owner) for (size_t i=0;i<SURFACE_MAX;++i) if (pool.objects[i].owner==owner) pool.objects[i].retired=true; }
void graphics_surfaces_retire_window(uint64_t window) { if (ready) surfaces_retire_window(&pool,window); }
void graphics_surfaces_end_session(void) { if (ready) for (size_t i=0;i<SURFACE_MAX;++i) if (pool.objects[i].id) pool.objects[i].retired=true; }
void graphics_surfaces_collect(void) { if (ready && pool.bytes) { process_preempt_disable();(void)surfaces_collect(&pool);process_preempt_enable(); } }
size_t graphics_surfaces_bytes(void) { uint64_t flags=hal_interrupt_save();size_t n=pool.bytes;hal_interrupt_restore(flags);return n; }
static bool hold(void *ctx,uint64_t handle,uint64_t window,uint64_t owner,struct surface_ref *ref) {
    (void)ctx;uint64_t flags=hal_interrupt_save();const struct surface_object *s=surface_info(&pool,handle);
    bool ok=ready && s && s->owner==owner && s->window==window && surface_hold(&pool,handle,process_current_pid(),ref);hal_interrupt_restore(flags);return ok;
}
static bool drop(void *ctx,struct surface_ref *ref) { (void)ctx;uint64_t flags=hal_interrupt_save();bool ok=surface_drop(&pool,ref);hal_interrupt_restore(flags);return ok; }
static bool acquire(void *ctx,const struct surface_ref *ref,struct surface_view *view) { (void)ctx;uint64_t flags=hal_interrupt_save();bool ok=surface_acquire(&pool,ref,view);hal_interrupt_restore(flags);return ok; }
static bool release_view(void *ctx,struct surface_view *view) { (void)ctx;uint64_t flags=hal_interrupt_save();bool ok=surface_release(&pool,view);hal_interrupt_restore(flags);return ok; }
const struct comp_surfaces *graphics_surface_provider(void) { static const struct comp_surfaces ops={hold,drop,acquire,release_view};return &ops; }
int64_t sys_gui_surface(struct address_space *space,uint64_t operation,uint64_t pointer,uint64_t bytes) {
    if (operation>GUI_SURFACE_DESTROY || bytes!=sizeof(struct gui_surface_request)) return -USER_EINVAL;
    struct gui_surface_request r;if (!hal_memory_user_copy(space,pointer,&r,sizeof r,false)) return -USER_EFAULT;
    if (r.reserved || r.reserved2 || r.generation) return -USER_EINVAL;
    uint64_t owner=process_current_pid();
    if (operation==GUI_SURFACE_CREATE) {
        if (r.handle || r.offset || r.buffer || r.bytes || !r.window) return -USER_EINVAL;
        process_preempt_disable();int64_t result=gui_ipc_surface_room(owner,r.window);
        if (!result) result=initialize() ? surface_create(&pool,owner,r.window,r.width,r.height):-USER_ENOMEM;
        process_preempt_enable();return result;
    }
    if (r.width || r.height || r.window || !r.handle) return -USER_EINVAL;
    if (operation!=GUI_SURFACE_WRITE && (r.offset || r.buffer || r.bytes)) return -USER_EINVAL;
    uint8_t bounce[4096];
    if (operation==GUI_SURFACE_WRITE) {
        if (!r.bytes || r.bytes>sizeof bounce || (r.bytes&3) || (r.offset&3)) return -USER_EINVAL;
        if (!hal_memory_user_copy(space,r.buffer,bounce,r.bytes,false)) return -USER_EFAULT;
    }
    uint64_t flags=hal_interrupt_save();const struct surface_object *s=surface_info(&pool,r.handle);int64_t result;
    if (!s || s->owner!=owner || s->retired) result=-USER_EACCES;
    else if ((result=gui_ipc_surface_room(owner,s->window))!=0) {}
    else if (operation==GUI_SURFACE_WRITE) result=surface_write(&pool,owner,r.handle,r.offset,bounce,r.bytes);
    else if (operation==GUI_SURFACE_COMMIT) {
        result=surface_commit(&pool,owner,r.handle);
        if (result>0) { int64_t sent=gui_ipc_surface_event(owner,s->window,s->id,(uint64_t)result,(uint32_t)s->buffers[0].width,(uint32_t)s->buffers[0].height);KASSERT(!sent); }
    } else {
        result=surface_retire(&pool,owner,r.handle);
        if (!result) { int64_t sent=gui_ipc_surface_event(owner,s->window,0,0,0,0);KASSERT(!sent); }
    }
    hal_interrupt_restore(flags);return result;
}
