#ifndef NEXUS_GRAPHICS_PRESENT_KERNEL_H
#define NEXUS_GRAPHICS_PRESENT_KERNEL_H
#include <graphics_present.h>
#include <process.h>
/* Zero initialize. Use from creator PID, IRQ-enabled task context only.
 * Join all users/waiters before releasing the struct itself; no SMP guarantee. */
struct gfx_present_kernel {
    struct gfx_presenter presenter;
    struct process_event changed;
    uint64_t owner;
};
struct video_mode;
enum gfx_present_result gfx_present_kernel_init(struct gfx_present_kernel *,const struct gfx_surface *,unsigned int max_fps);
enum gfx_present_result gfx_present_kernel_destroy(struct gfx_present_kernel *);
/* Blocks on change if idle, sleeps to deadline if limited. No busy wait.
 * BUSY returns immediately; caller may sleep/yield instead of retry spinning. */
enum gfx_present_result gfx_present_kernel_wait(struct gfx_present_kernel *);
void graphics_present_selftest(const struct video_mode *);
void cursor_selftest(const struct video_mode *);
void graphics_resources_selftest(const struct video_mode *);
void window_selftest(const struct video_mode *);
#endif
