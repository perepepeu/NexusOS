#ifndef NEXUS_WINDOW_IPC_H
#define NEXUS_WINDOW_IPC_H
#include <window_manager.h>
typedef int64_t (*wm_send_fn)(void *,uint64_t,const struct gui_message *);
struct wm_service {
    struct window_manager manager;
    struct gui_connection server;
    wm_send_fn send;void *context;
    char titles[WM_MAX][WM_TITLE_MAX+1];size_t title_bytes[WM_MAX];
};
bool wm_service_init(struct wm_service *,struct gui_connection,struct gfx_rect,wm_send_fn,void *);
int64_t wm_service_packet(struct wm_service *,const struct gui_packet *);
int64_t wm_service_action(struct wm_service *,uint64_t actor,uint64_t id,enum wm_action,int32_t,int32_t);
int64_t wm_service_pointer(struct wm_service *,int32_t,int32_t,uint8_t,bool *consumed);
#endif
