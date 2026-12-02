#include <libgui.h>
#include <gui_ipc.h>
#include <graphics_surfaces.h>
static int64_t open_gui(void *c,struct gui_connection *out) { (void)c;return gui_open(out); }
static int64_t send_gui(void *c,uint64_t id,const struct gui_message *m) { (void)c;return gui_send(id,m); }
static int64_t receive_gui(void *c,uint64_t id,struct gui_packet *p,uint64_t timeout) { (void)c;return gui_receive(id,p,timeout); }
static int64_t close_gui(void *c,uint64_t id) { (void)c;return gui_close(id); }
static int64_t create(void *c,uint64_t id,uint32_t w,uint32_t h) { (void)c;return gui_surface_create(id,w,h); }
static int64_t write_pixels(void *c,uint64_t id,size_t at,const void *p,uint32_t n) { (void)c;return gui_surface_write(id,at,p,n); }
static int64_t commit(void *c,uint64_t id) { (void)c;return gui_surface_commit(id); }
static int64_t destroy(void *c,uint64_t id) { (void)c;return gui_surface_destroy(id); }
struct lg_transport lg_native_transport(void) { return (struct lg_transport){open_gui,send_gui,receive_gui,close_gui,create,write_pixels,commit,destroy}; }
