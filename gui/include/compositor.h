#ifndef NEXUS_COMPOSITOR_H
#define NEXUS_COMPOSITOR_H
#include <window_manager.h>
#include <animation.h>
#include <surfaces.h>
#include <graphics_present.h>
enum { COMP_NODES=16 };
enum comp_effect { COMP_INSTANT,COMP_SIMPLE,COMP_GENIE };
struct comp_config { bool animations,adaptive;unsigned int duration_ms;enum anim_curve curve;enum comp_effect effect; };
struct comp_surfaces {
    bool (*hold)(void *,uint64_t handle,uint64_t window,uint64_t owner,struct surface_ref *);
    bool (*drop)(void *,struct surface_ref *);
    bool (*acquire)(void *,const struct surface_ref *,struct surface_view *);
    bool (*release)(void *,struct surface_view *);
};
struct comp_node {
    struct wm_window window;
    struct surface_ref ref;struct surface_view pinned;
    struct animation animation;struct anim_pose pose;
    struct gfx_rect dock,full;
    uint32_t collapse_from,collapse_to,collapse;
    uint64_t content_generation;
    bool used,closing,hidden,simple;
};
struct comp_stats {
    uint64_t frames,render_ns,render_max_ns,damage_pixels,starts,completions,cancellations,occluded,clock_rollbacks;
    unsigned int active,peak,quality_reductions;
};
struct compositor {
    bool (*background)(void *,struct gfx_context *);void *background_context;
    struct comp_node nodes[COMP_NODES];unsigned int order[COMP_NODES],count;
    struct gfx_rect damage[32];unsigned int damage_count;
    uint32_t width,height;uint64_t focus,last_time;
    struct gfx_surface scratch;struct comp_surfaces surfaces;void *context;
    struct comp_config config;enum comp_effect effective;unsigned int slow;
    struct comp_stats stats;
};
bool comp_init(struct compositor *,uint32_t width,uint32_t height,void *scratch,size_t bytes,struct comp_surfaces,void *,struct comp_config);
bool comp_configure(struct compositor *,struct comp_config,uint64_t now);
void comp_background(struct compositor *,bool (*)(void *,struct gfx_context *),void *);
bool comp_sync(struct compositor *,const struct window_manager *,uint64_t now);
bool comp_bind(struct compositor *,uint64_t window,uint64_t surface,uint64_t now);
void comp_unbind(struct compositor *,uint64_t window);
bool comp_dock(struct compositor *,uint64_t window,struct gfx_rect actual_icon,uint64_t now);
bool comp_tick(struct compositor *,uint64_t now);
void comp_cancel(struct compositor *,uint64_t window);
void comp_destroy(struct compositor *);
void comp_feedback(struct compositor *,uint64_t render_ns);
void comp_damage(struct compositor *,struct gfx_rect);
/* Caller owns frame lease. Paints only damage; cursor remains the presenter's
 * last overlay. Optional overlay is called with each damaged clip. */
bool comp_render(struct compositor *,struct gfx_frame *,void (*overlay)(void *,struct gfx_context *),void *);
const struct comp_node *comp_find(const struct compositor *,uint64_t window);
#endif
