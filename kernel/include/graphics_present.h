#ifndef NEXUS_GRAPHICS_PRESENT_H
#define NEXUS_GRAPHICS_PRESENT_H
#include <graphics2d.h>
#include <graphics_cursor.h>
#include <hal/atomic.h>

enum { GFX_DAMAGE_MAX=32, GFX_PRESENT_MAX_FPS=60, GFX_PRESENT_MAX_BYTES=16*1024*1024 };
enum gfx_quality { GFX_QUALITY_HIGH, GFX_QUALITY_MEDIUM, GFX_QUALITY_LOW };
enum gfx_present_result { GFX_PRESENT_OK, GFX_PRESENT_IDLE, GFX_PRESENT_DEFERRED, GFX_PRESENT_BUSY, GFX_PRESENT_INVALID, GFX_PRESENT_MEMORY, GFX_PRESENT_CLOCK };
struct gfx_present_config { unsigned int max_fps; enum gfx_quality quality; bool adaptive; size_t byte_budget; };
struct gfx_present_ops {
    void *(*allocate)(void *,size_t);
    void (*release)(void *,void *,size_t);
    uint64_t (*now_ns)(void *);
    uint64_t (*current_id)(void *); /* Nonzero task identity, zero rejects foreign caller. */
    void (*notify)(void *); /* Optional; runs after unlocking. */
};
struct gfx_present_stats {
    uint64_t frames, commits, idle_calls, deferred_calls, merges, copied_pixels;
    uint64_t render_ns, render_max_ns, present_ns, present_max_ns, frame_ns, frame_max_ns, clock_anomalies;
    size_t buffer_bytes;
    unsigned int dirty_count, effective_fps;
    enum gfx_quality quality;
};
struct gfx_present_profile { bool antialias, transparency; unsigned int shadow_blur, max_fps; };
struct gfx_present_state {
    struct gfx_surface output, buffers[2];
    struct gfx_rect dirty[GFX_DAMAGE_MAX];
    struct gfx_present_ops ops; void *context;
    struct gfx_present_config config; struct gfx_present_stats stats;
    struct gfx_cursor cursor,displayed_cursor;
    uint64_t generation, lease, render_start, pending_render, last_present;
    unsigned int front, dirty_count, slow_frames;
    bool ready, active, presented, cursor_pending;
};
/* Zero initialize. Do not copy live presenters or keep frames after end/abort.
 * Caller owns output/exclusive display access. Callbacks own two unique buffers.
 * CAS is try-only: no spin, no IRQ masking while drawing/copying. */
struct gfx_presenter { hal_atomic_u32 held; struct gfx_present_state state; };
struct gfx_frame {
    struct gfx_context canvas;
    struct gfx_presenter *presenter;
    uint64_t generation, owner;
    uint64_t (*identity)(void *); void *identity_context;
    struct gfx_present_profile profile;
};
enum gfx_present_result gfx_present_init(struct gfx_presenter *,const struct gfx_surface *,struct gfx_present_config,const struct gfx_present_ops *,void *);
enum gfx_present_result gfx_present_destroy(struct gfx_presenter *);
enum gfx_present_result gfx_frame_begin(struct gfx_presenter *,struct gfx_frame *);
/* Declare region before rendering; sets canvas clip and accumulates damage. */
bool gfx_frame_region(struct gfx_frame *,struct gfx_rect);
enum gfx_present_result gfx_frame_end(struct gfx_frame *);
/* Discards all pending edits, restores damaged back pixels from last front. */
enum gfx_present_result gfx_frame_abort(struct gfx_frame *);
enum gfx_present_result gfx_present_query(struct gfx_presenter *,uint64_t *wait_ns);
enum gfx_present_result gfx_present(struct gfx_presenter *,uint64_t *wait_ns);
enum gfx_present_result gfx_present_configure(struct gfx_presenter *,unsigned int max_fps,enum gfx_quality,bool adaptive);
enum gfx_present_result gfx_present_snapshot(struct gfx_presenter *,struct gfx_present_stats *);
/* Overlay is composed after scene copies, never into front/back scene buffers. */
enum gfx_present_result gfx_present_cursor_update(struct gfx_presenter *,const struct gfx_cursor *);
enum gfx_present_result gfx_present_cursor_snapshot(struct gfx_presenter *,struct gfx_cursor *);
#endif
