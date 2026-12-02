#ifndef NEXUS_LIBGUI_EXAMPLE_H
#define NEXUS_LIBGUI_EXAMPLE_H
#include <libgui.h>
#include <elf_runtime.h>
static struct lg_app app;
static uint8_t pixels[216*144*4];
static const char *pending_status;
static void status(const char *s) { pending_status=s; }
static bool initialize(const uint64_t *stack,const char *name) {
    return elf_start_valid(stack,name) && lg_init(&app,LG_API_VERSION,sizeof app,lg_native_transport(),NULL,pixels,sizeof pixels,216,144);
}
static bool add(uint32_t id,enum lg_kind kind,int32_t x,int32_t y,uint32_t w,uint32_t h,const char *s) { return lg_add(&app,id,kind,(struct gfx_rect){x,y,w,h},s); }
static int run(void (*action)(const struct lg_event *)) {
    while (!app.closed) {
        int64_t r=lg_present(&app);if (r==-USER_ENOTCONN || r==-USER_EACCES) break;
        if (r<0 && r!=-USER_EAGAIN && r!=-USER_EBUSY) { (void)lg_shutdown(&app);return 31; }
        if (r>0 && !app.dirty && pending_status) { int64_t sent=lg_title(&app,pending_status);if (!sent) pending_status=NULL;else if (sent!=-USER_EAGAIN) { (void)lg_shutdown(&app);return 34; }else lg_invalidate(&app); }
        struct lg_event e;r=lg_next(&app,app.publishing || (app.dirty && !app.hidden) ? 10:GUI_IPC_WAIT_FOREVER,&e);
        if (r==-USER_ETIMEDOUT || r==-USER_EAGAIN) continue;
        if (r==-USER_ENOTCONN) break;
        if (r) { (void)lg_shutdown(&app);return 32; }
        action(&e);
    }
    return lg_shutdown(&app) ? 33:0;
}
#endif
