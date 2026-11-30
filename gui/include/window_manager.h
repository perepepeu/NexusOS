#ifndef NEXUS_WINDOW_MANAGER_H
#define NEXUS_WINDOW_MANAGER_H
#include <graphics_icons.h>
#include <gui_ipc_abi.h>
enum { WM_MAX=8,WM_TITLE_MAX=127,WM_MIN_WIDTH=160,WM_MIN_HEIGHT=100,WM_TITLE_HEIGHT=28,WM_RADIUS=10 };
enum wm_state { WM_NORMAL,WM_MINIMIZED,WM_MAXIMIZED };
enum wm_action { WM_MOVE,WM_RESIZE,WM_MINIMIZE,WM_MAXIMIZE,WM_RESTORE,WM_CLOSE,WM_FOCUS };
enum wm_part { WM_NONE,WM_CONTENT,WM_TITLE,WM_BUTTON_CLOSE,WM_BUTTON_MINIMIZE,WM_BUTTON_MAXIMIZE,WM_EDGE };
enum { WM_LEFT=1,WM_RIGHT=2,WM_TOP=4,WM_BOTTOM=8 };
struct wm_window {
    uint64_t id,endpoint,pid;
    struct gfx_rect rect,normal;
    enum wm_state state,resume;
    enum gfx_icon icon;
    char title[WM_TITLE_MAX+1];
};
struct wm_hit { uint64_t id;enum wm_part part;unsigned int edges; };
struct wm_dock_entry { uint64_t window,pid,endpoint;enum gfx_icon icon;bool minimized,active; };
struct window_manager {
    struct wm_window windows[WM_MAX];
    unsigned int z[WM_MAX],count;
    struct gfx_rect workarea;
    uint64_t focus,capture;
    struct gfx_rect drag_start;
    int32_t anchor_x,anchor_y;
    enum wm_part capture_part;
    unsigned int edges;
    bool left,resync;
};
bool wm_init(struct window_manager *,struct gfx_rect workarea);
const struct wm_window *wm_find(const struct window_manager *,uint64_t);
bool wm_create(struct window_manager *,uint64_t id,uint64_t endpoint,uint64_t pid,struct gfx_rect,enum gfx_icon,const char *,size_t);
/* Actor is the verified endpoint, never a PID supplied by a client. Zero is
 * private server authority and must not be exposed as a client API. */
bool wm_apply(struct window_manager *,uint64_t actor,uint64_t id,enum wm_action,int32_t,int32_t);
bool wm_set_title(struct window_manager *,uint64_t actor,uint64_t,const char *,size_t);
bool wm_set_icon(struct window_manager *,uint64_t actor,uint64_t,enum gfx_icon);
void wm_reap(struct window_manager *,uint64_t endpoint);
struct wm_hit wm_hit_test(const struct window_manager *,int32_t,int32_t);
/* True means decorations consumed the event. Coordinates are absolute. */
bool wm_pointer(struct window_manager *,int32_t,int32_t,uint8_t buttons);
void wm_cancel_pointer(struct window_manager *);
size_t wm_dock_entries(const struct window_manager *,struct wm_dock_entry *,size_t);
struct gfx_rect wm_content(const struct wm_window *);
bool wm_paint(const struct window_manager *,struct gfx_context *);
#endif
