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
#include <compositor.h>
#include <graphics_surfaces.h>
#include <boot_info.h>
/* Diagnostic supervisor only. The reusable model/IPC/painter live in gui/;
 * no manager task or policy is installed in the normal kernel boot. */
static struct wm_service service;
static struct compositor compositor;static bool composing,toolkit;
static unsigned int dock_count;
static uint64_t input_latency_max,input_latency_total,input_events;
static uint64_t animation_ns,animation_frames,last_frame_ns;static bool last_active;
static struct process_info cpu_processes[PROCESS_MAX];static struct thread_info cpu_threads[THREAD_MAX];
static void cpu_sample(uint64_t *cpu,uint64_t *idle) {
    size_t count=process_snapshot(cpu_processes,PROCESS_MAX);for (size_t i=0;i<count;++i) if (cpu_processes[i].pid==process_current_pid()) *cpu=cpu_processes[i].cpu_ticks;
    count=thread_snapshot(cpu_threads,THREAD_MAX);for (size_t i=0;i<count;++i) if (!cpu_threads[i].tid) *idle=cpu_threads[i].cpu_ticks;
}
static void number(const char *name,uint64_t value) { char text[21];text_u64(text,value);serial_write(name);serial_write(text); }
static void snapshot(uint64_t serial,const struct gfx_cursor *cursor) {
    uint64_t flags=hal_interrupt_save();serial_write("Windows snapshot:");number(" serial=",serial);number(" focus=",service.manager.focus);number(" count=",service.manager.count);number(" x=",(uint32_t)cursor->x);number(" y=",(uint32_t)cursor->y);serial_write("\n");
    for (unsigned int z=0;z<service.manager.count;++z) {
        const struct wm_window *w=&service.manager.windows[service.manager.z[z]];serial_write("Window:");number(" z=",z);number(" slot=",service.manager.z[z]);number(" id=",w->id);number(" endpoint=",w->endpoint);number(" pid=",w->pid);
        number(" x=",(uint32_t)w->rect.x);number(" y=",(uint32_t)w->rect.y);number(" w=",w->rect.width);number(" h=",w->rect.height);number(" state=",w->state);number(" icon=",w->icon);serial_write(" title=");serial_write(w->title);serial_write("\n");
    }
    serial_write("Windows snapshot end.\n");hal_interrupt_restore(flags);
    if (composing) {
        flags=hal_interrupt_save();serial_write("Composite:");number(" serial=",serial);number(" now=",hal_time_monotonic_ns());number(" active=",compositor.stats.active);number(" peak=",compositor.stats.peak);number(" effect=",compositor.effective);number(" enabled=",compositor.config.animations);number(" duration=",compositor.config.duration_ms);number(" bytes=",graphics_surfaces_bytes());number(" frames=",compositor.stats.frames);serial_write("\n");
        for (unsigned int i=0;i<COMP_NODES;++i) if (compositor.nodes[i].used) {
            const struct comp_node *n=&compositor.nodes[i];serial_write("Layer:");number(" id=",n->window.id);number(" kind=",n->animation.kind);number(" p=",n->animation.progress);number(" collapse=",n->collapse);number(" opacity=",n->pose.opacity);number(" hidden=",n->hidden);number(" closing=",n->closing);number(" surface=",n->ref.object);number(" generation=",n->content_generation);number(" dx=",(uint32_t)n->dock.x);number(" dy=",(uint32_t)n->dock.y);serial_write("\n");
        }
        serial_write("Composite end.\n");hal_interrupt_restore(flags);
    }
}
static int64_t send(void *unused,uint64_t endpoint,const struct gui_message *m) { (void)unused;return gui_ipc_send(endpoint,m); }
static void dock(struct gfx_context *c) {
    (void)gfx_fill_rect(c,(struct gfx_rect){0,432,640,48},0xff101419);
    struct wm_dock_entry entries[COMP_NODES];size_t count=wm_dock_entries(&service.manager,entries,WM_MAX);
    if (composing) {
        count=0;for (unsigned int i=0;i<COMP_NODES;++i) if (compositor.nodes[i].used) {
            const struct comp_node *n=&compositor.nodes[i];entries[count++]=(struct wm_dock_entry){n->window.id,n->window.pid,n->window.endpoint,n->window.icon,n->hidden || n->window.state==WM_MINIMIZED,service.manager.focus==n->window.id};
        }
    }
    for (size_t i=0;i<count;++i) {
        int32_t x=8+(int32_t)i*(composing ? 36:40);(void)gfx_round_rect(c,(struct gfx_rect){x,438,32,34},7,entries[i].active ? 0xff4c5662:0xff272b32,true,true);
        (void)gfx_icon_draw(c,entries[i].icon,x+4,441,entries[i].minimized ? 0xff7c8996:0xffe8ebef);
        if (entries[i].minimized) (void)gfx_line(c,x+10,474,x+22,474,0xff80b8d9);
    }
}
static void overlay(void *unused,struct gfx_context *context) { (void)unused;dock(context); }
static void composite_redraw(struct gfx_present_kernel *presenter,const struct gfx_cursor *cursor) {
    uint64_t now=hal_time_monotonic_ns();KASSERT(comp_sync(&compositor,&service.manager,now));
    unsigned int icon=0;for (unsigned int i=0;i<COMP_NODES;++i) if (compositor.nodes[i].used) {
        KASSERT(comp_dock(&compositor,compositor.nodes[i].window.id,(struct gfx_rect){12+(int32_t)icon++*36,442,24,24},now));
    }
    if (icon!=dock_count) { comp_damage(&compositor,(struct gfx_rect){0,432,640,48});dock_count=icon; }
    if (compositor.damage_count) {
        struct gfx_frame frame;uint64_t start=hal_time_monotonic_ns();KASSERT(gfx_frame_begin(&presenter->presenter,&frame)==GFX_PRESENT_OK);
        KASSERT(comp_render(&compositor,&frame,overlay,NULL));KASSERT(gfx_frame_end(&frame)==GFX_PRESENT_OK);comp_feedback(&compositor,hal_time_monotonic_ns()-start);
    }
    KASSERT(gfx_present_cursor_update(&presenter->presenter,cursor)==GFX_PRESENT_OK);
    uint64_t wait=0;enum gfx_present_result result=gfx_present(&presenter->presenter,&wait);
    if (result==GFX_PRESENT_DEFERRED) { KASSERT(gfx_present_kernel_wait(presenter)==GFX_PRESENT_OK);result=gfx_present(&presenter->presenter,&wait); }
    KASSERT(result==GFX_PRESENT_OK || result==GFX_PRESENT_IDLE);
    now=hal_time_monotonic_ns();if (last_active && now>=last_frame_ns) { animation_ns+=now-last_frame_ns;++animation_frames; }last_frame_ns=now;last_active=compositor.stats.active!=0;
    graphics_surfaces_collect();
}
static void redraw(struct gfx_present_kernel *presenter,const struct window_manager *before,bool initial,const struct gfx_cursor *cursor) {
    if (composing) { if (initial || memcmp(before,&service.manager,sizeof *before)) comp_damage(&compositor,(struct gfx_rect){0,432,640,48});composite_redraw(presenter,cursor);return; }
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
    toolkit=boot_option("selftest=libgui");composing=toolkit || boot_option("selftest=compositor");input_latency_max=input_latency_total=input_events=0;animation_ns=animation_frames=last_frame_ns=0;last_active=false;dock_count=0;
    const struct boot_program *program=programs_find(toolkit ? "gui-controls":composing ? "compositor-probe":"window-probe");KASSERT(program && program->validation==ELF64_OK);
    const struct boot_program *second=toolkit ? programs_find("gui-notes"):program;KASSERT(second && second->validation==ELF64_OK);
    struct pmm_stats before,after;pmm_get_stats(&before);struct heap_stats hb,ha;heap_get_stats(&hb);size_t resources=process_resource_count(process_current_pid());
    struct mouse_info mouse;mouse_snapshot(&mouse);KASSERT(mouse.ready);
    struct gfx_surface display;KASSERT(gfx_surface_from_text(&display,&mode->surface));display.width=640;display.height=480;
    uint8_t *saved=process_map_pages(300,VMM_WRITE);KASSERT(saved);for (size_t y=0;y<480;++y) memcpy(saved+y*2560,display.pixels+y*display.pitch,2560);
    struct gfx_present_kernel presenter={0};KASSERT(gfx_present_kernel_init(&presenter,&display,30)==GFX_PRESENT_OK);
    if (toolkit) KASSERT(gfx_present_configure(&presenter.presenter,30,GFX_QUALITY_LOW,false)==GFX_PRESENT_OK);
    uint8_t *scratch=NULL;
    if (composing) { scratch=process_map_pages(300,VMM_WRITE);KASSERT(scratch);KASSERT(comp_init(&compositor,640,480,scratch,300*HAL_PAGE_SIZE,*graphics_surface_provider(),NULL,(struct comp_config){true,!boot_option("compositor=fixed"),1000,ANIM_SMOOTH,COMP_GENIE})); }
    if (toolkit) KASSERT(comp_configure(&compositor,(struct comp_config){false,false,0,ANIM_SMOOTH,COMP_INSTANT},hal_time_monotonic_ns()));
    KASSERT(!gui_ipc_start(process_current_pid()));struct gui_connection server;KASSERT(!gui_ipc_open(&server));
    KASSERT(wm_service_init(&service,server,(struct gfx_rect){0,0,640,432},send,NULL));KASSERT(mouse_set_bounds(640,480));
    struct mouse_event pending;while (mouse_read(&pending)) {}
    struct mouse_info current;mouse_snapshot(&current);struct gfx_cursor cursor;KASSERT(gfx_cursor_init(&cursor,640,480));KASSERT(gfx_cursor_move(&cursor,current.x,current.y,current.buttons) && gfx_cursor_show(&cursor,true));
    struct window_manager empty={0};redraw(&presenter,&empty,true,&cursor);uint64_t serial=1;snapshot(serial,&cursor);
    uint64_t pids[2];process_preempt_disable();pids[0]=process_create_elf(toolkit ? "gui-controls":composing ? "compositor-a":"window-a",program->image,program->bytes,NULL);pids[1]=process_create_elf(toolkit ? "gui-notes":composing ? "compositor-b":"window-b",second->image,second->bytes,NULL);process_preempt_enable();KASSERT(pids[0] && pids[1]);
    uint64_t start=hal_time_ticks();bool done=false,killed=false;unsigned int disconnected=0;
    uint64_t cpu_start=0,idle_start=0;
    if (composing) cpu_sample(&cpu_start,&idle_start);
    while (!done && (disconnected<2 || (composing && compositor.stats.active)) && hal_time_ticks()-start<(toolkit ? 18000u:6000u)) {
        while (mouse_read(&pending)) {}
        struct gui_packet packet;int64_t result=gui_ipc_receive(server.handle,&packet,composing && compositor.stats.active ? 10:1000);
        if (result==-USER_ETIMEDOUT) { if (composing && compositor.stats.active) { struct window_manager previous=service.manager;redraw(&presenter,&previous,false,&cursor);snapshot(++serial,&cursor); }continue; }
        KASSERT(!result);
        struct window_manager previous=service.manager;const struct gui_message *m=&packet.message;
        if (composing && !packet.sender && m->opcode>=GUI_EVENT_KEY && m->opcode<=GUI_EVENT_SCROLL) {
            uint64_t now=hal_time_monotonic_ns(),latency=now>=packet.timestamp_ns ? now-packet.timestamp_ns:0;if (latency>input_latency_max) input_latency_max=latency;input_latency_total+=latency;++input_events;
        }
        if (!packet.sender && m->opcode==GUI_EVENT_KEY && m->data[5] && m->data[0]==0x58) { done=true;continue; }
        if (!packet.sender && m->opcode==GUI_EVENT_KEY && m->data[5] && m->data[0]==0x43) {
            if (!killed) { killed=process_kill(pids[1],-9);KASSERT(killed); }continue;
        }
        if (composing && !packet.sender && m->opcode==GUI_EVENT_KEY && m->data[5] && m->data[0]>=0x40 && m->data[0]<=0x42) {
            struct comp_config config=compositor.config;
            if (m->data[0]==0x40) config.effect=config.effect==COMP_GENIE ? COMP_SIMPLE:config.effect==COMP_SIMPLE ? COMP_INSTANT:COMP_GENIE;
            if (m->data[0]==0x41) config.animations=!config.animations;
            if (m->data[0]==0x42) config.duration_ms=config.duration_ms==1000 ? 250:1000;
            KASSERT(comp_configure(&compositor,config,hal_time_monotonic_ns()));redraw(&presenter,&previous,false,&cursor);snapshot(++serial,&cursor);continue;
        }
        if (composing && !packet.sender && m->opcode==GUI_EVENT_SURFACE) {
            uint64_t handle=(uint32_t)m->data[0]|(uint64_t)(uint32_t)m->data[1]<<32;
            KASSERT(comp_sync(&compositor,&service.manager,hal_time_monotonic_ns()));
            if (wm_find(&service.manager,m->object)) { if (handle) (void)comp_bind(&compositor,m->object,handle,hal_time_monotonic_ns());else comp_unbind(&compositor,m->object); }
            redraw(&presenter,&previous,false,&cursor);snapshot(++serial,&cursor);continue;
        }
        if (!packet.sender && m->opcode==GUI_EVENT_DISCONNECTED) ++disconnected;
        bool handled=false;
        if (!packet.sender && (m->opcode==GUI_EVENT_MOVE || m->opcode==GUI_EVENT_BUTTON)) {
            uint8_t buttons=(uint8_t)m->data[m->opcode==GUI_EVENT_MOVE ? 4:2];KASSERT(gfx_cursor_move(&cursor,m->data[0],m->data[1],buttons));
            if (m->opcode==GUI_EVENT_BUTTON && (m->data[3]&1) && (buttons&1) && m->data[1]>=432) {
                struct wm_dock_entry entries[COMP_NODES];size_t count=wm_dock_entries(&service.manager,entries,WM_MAX);
                if (composing) { count=0;for (unsigned int i=0;i<COMP_NODES;++i) if (compositor.nodes[i].used) { const struct comp_node *n=&compositor.nodes[i];entries[count++]=(struct wm_dock_entry){.window=n->window.id}; } }
                int32_t index=(m->data[0]-8)/(composing ? 36:40);
                if (m->data[0]>=8 && index>=0 && (size_t)index<count && wm_find(&service.manager,entries[index].window)) { result=wm_service_action(&service,0,entries[index].window,WM_RESTORE,0,0);KASSERT(result==0 || result==-USER_EAGAIN || result==-USER_EACCES || result==-USER_EINVAL); }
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
    if (composing) {
        uint64_t wall=hal_time_ticks()-start,cpu=cpu_start,idle=idle_start;cpu_sample(&cpu,&idle);
        uint64_t flags=hal_interrupt_save();serial_write("Composite metrics:");number(" wall_ticks=",wall);number(" server_ticks=",cpu-cpu_start);number(" idle_ticks=",idle-idle_start);number(" frames=",compositor.stats.frames);number(" animation_ns=",animation_ns);number(" animation_frames=",animation_frames);number(" render_max_ns=",compositor.stats.render_max_ns);number(" latency_max_ns=",input_latency_max);number(" latency_total_ns=",input_latency_total);number(" input_events=",input_events);number(" peak=",compositor.stats.peak);number(" reductions=",compositor.stats.quality_reductions);serial_write("\n");hal_interrupt_restore(flags);
        comp_destroy(&compositor);
    }
    for (unsigned int i=0;i<2;++i) { (void)process_kill(pids[i],-9);int status;KASSERT(process_wait(pids[i],&status));serial_write("Windows app result:");number(" pid=",pids[i]);number(" status=",status<0 ? (uint32_t)-(int64_t)status:(uint32_t)status);number(" negative=",status<0);serial_write("\n");KASSERT(status==0 || status==-9); }
    KASSERT(!gui_ipc_close(server.handle));KASSERT(gfx_present_kernel_destroy(&presenter)==GFX_PRESENT_OK);
    if (composing) { graphics_surfaces_collect();KASSERT(!graphics_surfaces_bytes() && process_resource_release(scratch)); }
    for (size_t y=0;y<480;++y) { memcpy(display.pixels+y*display.pitch,saved+y*2560,2560);KASSERT(!memcmp(display.pixels+y*display.pitch,saved+y*2560,2560)); }
    KASSERT(process_resource_release(saved));KASSERT(mouse_set_bounds(mouse.width,mouse.height));
    pmm_get_stats(&after);heap_get_stats(&ha);KASSERT(before.allocated_pages==after.allocated_pages && before.free_pages==after.free_pages && hb.requested_bytes==ha.requested_bytes && hb.mapped_bytes==ha.mapped_bytes && resources==process_resource_count(process_current_pid()));
    uint64_t flags=hal_interrupt_save();serial_write("Windows done: restored=1");number(" pmm_before=",before.allocated_pages);number(" pmm_after=",after.allocated_pages);number(" heap_before=",hb.requested_bytes);number(" heap_after=",ha.requested_bytes);number(" snapshots=",serial);serial_write("\n");hal_interrupt_restore(flags);
}
