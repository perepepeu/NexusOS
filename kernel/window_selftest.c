#include <window_ipc.h>
#include <gui_ipc.h>
#include <graphics_present_kernel.h>
#include <video.h>
#include <programs.h>
#include <serial.h>
#include <table.h>
#include <pmm.h>
#include <heap.h>
#include <vmm.h>
#include <process_resources.h>
#include <hal/time.h>
#include <hal/interrupts.h>
#include <runtime.h>
#include <panic.h>
/* Diagnostic supervisor only. The reusable model/IPC/painter live in gui/;
 * no manager task or policy is installed in the normal kernel boot. */
static struct wm_service service;
static void number(const char *name,uint64_t value) { char text[21];text_u64(text,value);serial_write(name);serial_write(text); }
static void snapshot(uint64_t serial,const struct gfx_cursor *cursor) {
    uint64_t flags=hal_interrupt_save();serial_write("Windows snapshot:");number(" serial=",serial);number(" focus=",service.manager.focus);number(" count=",service.manager.count);number(" x=",(uint32_t)cursor->x);number(" y=",(uint32_t)cursor->y);serial_write("\n");
    for (unsigned int z=0;z<service.manager.count;++z) {
        const struct wm_window *w=&service.manager.windows[service.manager.z[z]];serial_write("Window:");number(" z=",z);number(" slot=",service.manager.z[z]);number(" id=",w->id);number(" endpoint=",w->endpoint);number(" pid=",w->pid);
        number(" x=",(uint32_t)w->rect.x);number(" y=",(uint32_t)w->rect.y);number(" w=",w->rect.width);number(" h=",w->rect.height);number(" state=",w->state);number(" icon=",w->icon);serial_write(" title=");serial_write(w->title);serial_write("\n");
    }
    serial_write("Windows snapshot end.\n");hal_interrupt_restore(flags);
}
static int64_t send(void *unused,uint64_t endpoint,const struct gui_message *m) { (void)unused;return gui_ipc_send(endpoint,m); }
static void dock(struct gfx_context *c) {
    (void)gfx_fill_rect(c,(struct gfx_rect){0,432,640,48},0xff101419);
    struct wm_dock_entry entries[WM_MAX];size_t count=wm_dock_entries(&service.manager,entries,WM_MAX);
    for (size_t i=0;i<count;++i) {
        int32_t x=8+(int32_t)i*40;(void)gfx_round_rect(c,(struct gfx_rect){x,438,32,34},7,entries[i].active ? 0xff4c5662:0xff272b32,true,true);
        (void)gfx_icon_draw(c,entries[i].icon,x+4,441,entries[i].minimized ? 0xff7c8996:0xffe8ebef);
        if (entries[i].minimized) (void)gfx_line(c,x+10,474,x+22,474,0xff80b8d9);
    }
}
static void redraw(struct gfx_present_kernel *presenter,const struct window_manager *before,bool initial,const struct gfx_cursor *cursor) {
    bool changed=initial || memcmp(before,&service.manager,sizeof *before);
    if (changed) {
        int32_t x0=640,y0=432,x1=0,y1=0;
        for (unsigned int i=0;i<WM_MAX;++i) for (unsigned int side=0;side<2;++side) {
            const struct wm_window *w=side ? &service.manager.windows[i]:&before->windows[i];if (!w->id || w->state==WM_MINIMIZED) continue;
            if (w->rect.x<x0) x0=w->rect.x;
            if (w->rect.y<y0) y0=w->rect.y;
            if (w->rect.x+(int32_t)w->rect.width>x1) x1=w->rect.x+(int32_t)w->rect.width;
            if (w->rect.y+(int32_t)w->rect.height>y1) y1=w->rect.y+(int32_t)w->rect.height;
        }
        if (initial) { x0=y0=0;x1=640;y1=432; }
        struct gfx_frame frame;KASSERT(gfx_frame_begin(&presenter->presenter,&frame)==GFX_PRESENT_OK);
        if (x0<x1 && y0<y1) {
            KASSERT(gfx_frame_region(&frame,(struct gfx_rect){x0,y0,(uint32_t)(x1-x0),(uint32_t)(y1-y0)}));
            KASSERT(gfx_clear(&frame.canvas,0xff15191f));KASSERT(wm_paint(&service.manager,&frame.canvas));
        }
        KASSERT(gfx_frame_region(&frame,(struct gfx_rect){0,432,640,48}));dock(&frame.canvas);
        KASSERT(gfx_frame_end(&frame)==GFX_PRESENT_OK);
    }
    KASSERT(gfx_present_cursor_update(&presenter->presenter,cursor)==GFX_PRESENT_OK);
    uint64_t wait=0;enum gfx_present_result result=gfx_present(&presenter->presenter,&wait);
    if (result==GFX_PRESENT_DEFERRED) { KASSERT(gfx_present_kernel_wait(presenter)==GFX_PRESENT_OK);result=gfx_present(&presenter->presenter,&wait); }
    KASSERT(result==GFX_PRESENT_OK || result==GFX_PRESENT_IDLE);
}
void window_selftest(const struct video_mode *mode) {
    KASSERT(mode && mode->surface.width>=640 && mode->surface.height>=480);
    const struct boot_program *program=programs_find("window-probe");KASSERT(program && program->validation==ELF64_OK);
    struct pmm_stats before,after;pmm_get_stats(&before);struct heap_stats hb,ha;heap_get_stats(&hb);size_t resources=process_resource_count(process_current_pid());
    struct mouse_info mouse;mouse_snapshot(&mouse);KASSERT(mouse.ready);
    struct gfx_surface display;KASSERT(gfx_surface_from_text(&display,&mode->surface));display.width=640;display.height=480;
    uint8_t *saved=process_map_pages(300,VMM_WRITE);KASSERT(saved);for (size_t y=0;y<480;++y) memcpy(saved+y*2560,display.pixels+y*display.pitch,2560);
    struct gfx_present_kernel presenter={0};KASSERT(gfx_present_kernel_init(&presenter,&display,30)==GFX_PRESENT_OK);
    KASSERT(!gui_ipc_start(process_current_pid()));struct gui_connection server;KASSERT(!gui_ipc_open(&server));
    KASSERT(wm_service_init(&service,server,(struct gfx_rect){0,0,640,432},send,NULL));KASSERT(mouse_set_bounds(640,480));
    struct mouse_event pending;while (mouse_read(&pending)) {}
    struct mouse_info current;mouse_snapshot(&current);struct gfx_cursor cursor;KASSERT(gfx_cursor_init(&cursor,640,480));KASSERT(gfx_cursor_move(&cursor,current.x,current.y,current.buttons) && gfx_cursor_show(&cursor,true));
    struct window_manager empty={0};redraw(&presenter,&empty,true,&cursor);uint64_t serial=1;snapshot(serial,&cursor);
    uint64_t pids[2];process_preempt_disable();pids[0]=process_create_elf("window-a",program->image,program->bytes,NULL);pids[1]=process_create_elf("window-b",program->image,program->bytes,NULL);process_preempt_enable();KASSERT(pids[0] && pids[1]);
    uint64_t start=hal_time_ticks();bool done=false,killed=false;unsigned int disconnected=0;
    while (!done && disconnected<2 && hal_time_ticks()-start<6000) {
        while (mouse_read(&pending)) {}
        struct gui_packet packet;int64_t result=gui_ipc_receive(server.handle,&packet,1000);
        if (result==-USER_ETIMEDOUT) continue;
        KASSERT(!result);
        struct window_manager previous=service.manager;const struct gui_message *m=&packet.message;
        if (!packet.sender && m->opcode==GUI_EVENT_KEY && m->data[5] && m->data[0]==0x58) { done=true;continue; }
        if (!packet.sender && m->opcode==GUI_EVENT_KEY && m->data[5] && m->data[0]==0x43) {
            if (!killed) { killed=process_kill(pids[1],-9);KASSERT(killed); }continue;
        }
        if (!packet.sender && m->opcode==GUI_EVENT_DISCONNECTED) ++disconnected;
        bool handled=false;
        if (!packet.sender && (m->opcode==GUI_EVENT_MOVE || m->opcode==GUI_EVENT_BUTTON)) {
            uint8_t buttons=(uint8_t)m->data[m->opcode==GUI_EVENT_MOVE ? 4:2];KASSERT(gfx_cursor_move(&cursor,m->data[0],m->data[1],buttons));
            if (m->opcode==GUI_EVENT_BUTTON && (m->data[3]&1) && (buttons&1) && m->data[1]>=432) {
                struct wm_dock_entry entries[WM_MAX];size_t count=wm_dock_entries(&service.manager,entries,WM_MAX);
                int32_t index=(m->data[0]-8)/40;
                if (m->data[0]>=8 && index>=0 && (size_t)index<count) { result=wm_service_action(&service,0,entries[index].window,WM_RESTORE,0,0);KASSERT(result==0 || result==-USER_EAGAIN); }
                wm_cancel_pointer(&service.manager);handled=true;
            }
        }
        if (!handled) {
            result=wm_service_packet(&service,&packet);
            if (result==-USER_ENOTCONN) { done=true;continue; }
            KASSERT(result==0 || result==-USER_EAGAIN || result==-USER_EACCES || result==-USER_EINVAL);
        }
        struct wm_hit hit=wm_hit_test(&service.manager,cursor.x,cursor.y);enum gfx_cursor_shape shape=GFX_CURSOR_ARROW;
        if (hit.part==WM_EDGE) {
            bool horizontal=hit.edges&(WM_LEFT|WM_RIGHT),vertical=hit.edges&(WM_TOP|WM_BOTTOM);
            shape=horizontal && vertical ? ((hit.edges==(WM_LEFT|WM_TOP) || hit.edges==(WM_RIGHT|WM_BOTTOM)) ? GFX_CURSOR_RESIZE_NW_SE:GFX_CURSOR_RESIZE_NE_SW):horizontal ? GFX_CURSOR_RESIZE_H:GFX_CURSOR_RESIZE_V;
        }
        KASSERT(gfx_cursor_style(&cursor,shape));redraw(&presenter,&previous,false,&cursor);snapshot(++serial,&cursor);
    }
    for (unsigned int i=0;i<2;++i) { (void)process_kill(pids[i],-9);int status;KASSERT(process_wait(pids[i],&status) && (status==0 || status==-9)); }
    KASSERT(!gui_ipc_close(server.handle));KASSERT(gfx_present_kernel_destroy(&presenter)==GFX_PRESENT_OK);
    for (size_t y=0;y<480;++y) { memcpy(display.pixels+y*display.pitch,saved+y*2560,2560);KASSERT(!memcmp(display.pixels+y*display.pitch,saved+y*2560,2560)); }
    KASSERT(process_resource_release(saved));KASSERT(mouse_set_bounds(mouse.width,mouse.height));
    pmm_get_stats(&after);heap_get_stats(&ha);KASSERT(before.allocated_pages==after.allocated_pages && before.free_pages==after.free_pages && hb.requested_bytes==ha.requested_bytes && hb.mapped_bytes==ha.mapped_bytes && resources==process_resource_count(process_current_pid()));
    uint64_t flags=hal_interrupt_save();serial_write("Windows done: restored=1");number(" pmm_before=",before.allocated_pages);number(" pmm_after=",after.allocated_pages);number(" heap_before=",hb.requested_bytes);number(" heap_after=",ha.requested_bytes);number(" snapshots=",serial);serial_write("\n");hal_interrupt_restore(flags);
}
