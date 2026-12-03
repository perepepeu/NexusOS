#include <desktop_kernel.h>
#include <desktop.h>
#include <window_ipc.h>
#include <gui_ipc.h>
#include <compositor.h>
#include <graphics_surfaces.h>
#include <graphics_present_kernel.h>
#include <programs.h>
#include <settings.h>
#include <console.h>
#include <video.h>
#include <process.h>
#include <process_resources.h>
#include <pmm.h>
#include <heap.h>
#include <vmm.h>
#include <mouse.h>
#include <serial.h>
#include <table.h>
#include <power.h>
#include <syscall_abi.h>
#include <hal/page.h>
#include <hal/calendar.h>
#include <hal/time.h>
#include <hal/interrupts.h>
#include <runtime.h>

static struct {
    struct desktop ui;struct wm_service service;struct compositor compositor;
    struct gfx_present_kernel presenter;struct gfx_cursor cursor;
    struct gfx_surface display;uint8_t *saved,*scratch;size_t pages;
    struct process_info processes[PROCESS_MAX];
    enum desk_action_kind exit;bool failed,server;
    uint64_t pid,serial,start,last_clock;struct mouse_info mouse;
} session;
static const char *const programs[4]={"sysinfo","appearance","gui-controls","gui-notes"};
static void number(const char *s,uint64_t n) { char b[21];text_u64(b,n);serial_write(s);serial_write(b); }
static int64_t send_message(void *unused,uint64_t handle,const struct gui_message *m) { (void)unused;return gui_ipc_send(handle,m); }
static void damage(struct gfx_rect r) { comp_damage(&session.compositor,r); }
static struct gfx_rect dock_damage(void) { struct gfx_rect r=desk_dock(&session.ui);return (struct gfx_rect){r.x-10,(int32_t)session.ui.height-108,r.width+20,108}; }
static void menu_damage(struct gfx_rect r) { if(r.width && r.height)damage((struct gfx_rect){r.x-12,r.y-12,r.width+24,r.height+28}); }
static void snapshot(void) {
    if(!boot_option("selftest=desktop"))return;
    struct pmm_stats pmm;struct heap_stats heap;pmm_get_stats(&pmm);heap_get_stats(&heap);
    size_t process_count=process_snapshot(session.processes,PROCESS_MAX);uint64_t flags=hal_interrupt_save();struct desktop *d=&session.ui;
    serial_write("Desktop:");number(" serial=",++session.serial);number(" pid=",process_current_pid());number(" width=",d->width);number(" height=",d->height);number(" x=",(uint32_t)session.cursor.x);number(" y=",(uint32_t)session.cursor.y);number(" buttons=",session.cursor.buttons);number(" pmm_allocated=",pmm.allocated_pages);number(" heap_requested=",heap.requested_bytes);
    number(" menu=",d->menu);number(" focus=",d->focus);number(" count=",d->count);number(" wallpaper=",d->preferences.wallpaper);number(" animations=",d->preferences.animations);number(" duration=",d->preferences.duration_ms);number(" magnify=",d->preferences.magnify);number(" locale=",d->locale);number(" clock=",d->clock_valid);number(" hour=",d->hour);number(" minute=",d->minute);number(" frames=",session.compositor.stats.frames);serial_write("\n");
    for(unsigned int i=0;i<DESK_APPS;++i) { struct gfx_rect r=desk_icon(d,i);bool user=false;for(size_t j=0;j<process_count;++j)if(session.processes[j].pid==d->pids[i])user=session.processes[j].user_mode;serial_write("Desktop app:");number(" app=",i);number(" pid=",d->pids[i]);number(" user=",user);number(" x=",r.x);number(" y=",r.y);number(" size=",r.width);serial_write("\n"); }
    for(unsigned int i=0;i<d->count;++i) { const struct wm_window *w=wm_find(&session.service.manager,d->windows[i].id);if(!w)continue;
        const struct comp_node *node=comp_find(&session.compositor,w->id);serial_write("Desktop window:");number(" id=",w->id);number(" pid=",w->pid);number(" x=",w->rect.x);number(" y=",w->rect.y);number(" w=",w->rect.width);number(" h=",w->rect.height);number(" state=",w->state);number(" generation=",node ? node->content_generation:0);serial_write(" title=");serial_write(w->title);serial_write("\n"); }
    serial_write("Desktop end.\n");hal_interrupt_restore(flags);
}
static bool render(void) {
    struct desktop *d=&session.ui;uint64_t now=hal_time_monotonic_ns();uint64_t old_focus=d->focus_pid;
    desk_refresh(d,&session.service.manager);if(old_focus!=d->focus_pid)damage(dock_damage());
    if(desk_tick(d,now))damage(dock_damage());
    if(!comp_sync(&session.compositor,&session.service.manager,now))return false;
    for(unsigned int i=0;i<COMP_NODES;++i) if(session.compositor.nodes[i].used) {
        struct comp_node *n=&session.compositor.nodes[i];int app=desk_program_for_pid(d,n->window.pid);
        if(app>=0 && !comp_dock(&session.compositor,n->window.id,desk_icon(d,(unsigned int)app),now))return false;
    }
    if(session.compositor.damage_count) {
        struct gfx_frame frame;if(gfx_frame_begin(&session.presenter.presenter,&frame)!=GFX_PRESENT_OK)return false;
        uint64_t started=hal_time_monotonic_ns();if(!comp_render(&session.compositor,&frame,desk_overlay,d)) { (void)gfx_frame_abort(&frame);return false; }
        if(gfx_frame_end(&frame)!=GFX_PRESENT_OK)return false;
        comp_feedback(&session.compositor,hal_time_monotonic_ns()-started);
    }
    if(gfx_present_cursor_update(&session.presenter.presenter,&session.cursor)!=GFX_PRESENT_OK)return false;
    uint64_t wait;enum gfx_present_result r=gfx_present(&session.presenter.presenter,&wait);
    if(r==GFX_PRESENT_DEFERRED) { if(gfx_present_kernel_wait(&session.presenter)!=GFX_PRESENT_OK)return false;r=gfx_present(&session.presenter.presenter,&wait); }
    graphics_surfaces_collect();return r==GFX_PRESENT_OK || r==GFX_PRESENT_IDLE;
}
static void collect_apps(void) {
    size_t n=process_snapshot(session.processes,PROCESS_MAX);
    for(unsigned int app=0;app<4;++app) if(session.ui.pids[app]) {
        bool ended=true;for(size_t i=0;i<n;++i)if(session.processes[i].pid==session.ui.pids[app] && session.processes[i].state!=PROCESS_TERMINATED)ended=false;
        if(ended) { int status=0;(void)process_wait(session.ui.pids[app],&status);serial_write("Desktop application exit:");number(" app=",app);number(" status=",status<0 ? (uint64_t)-(int64_t)status:(uint64_t)status);number(" negative=",status<0);serial_write("\n");desk_program(&session.ui,app,0);damage(dock_damage()); }
    }
}
static void select_window(uint64_t id) {
    const struct wm_window *w=wm_find(&session.service.manager,id);if(!w)return;
    (void)wm_service_action(&session.service,0,id,w->state==WM_MINIMIZED ? WM_RESTORE:WM_FOCUS,0,0);
}
static void action(struct desk_action a) {
    if(a.kind==DESK_SELECT)select_window(a.window);
    else if(a.kind==DESK_LAUNCH && a.app<4) {
        collect_apps();uint64_t pid=session.ui.pids[a.app];
        if(pid) { for(unsigned int i=0;i<session.service.manager.count;++i) { const struct wm_window *w=&session.service.manager.windows[session.service.manager.z[session.service.manager.count-1-i]];if(w->pid==pid){select_window(w->id);break;} }return; }
        const struct boot_program *p=programs_find(programs[a.app]);if(!p || p->validation!=ELF64_OK)return;
        process_preempt_disable();pid=process_create_elf(programs[a.app],p->image,p->bytes,NULL);process_preempt_enable();
        if(pid) { desk_program(&session.ui,a.app,pid);damage(dock_damage()); }
    }else if(a.kind==DESK_EXIT || a.kind==DESK_SHUTDOWN || a.kind==DESK_REBOOT)session.exit=a.kind;
}
static void calendar(void) {
    struct hal_calendar_time t;bool valid=hal_calendar_read(&t);struct desktop *d=&session.ui;
    uint32_t h=valid ? t.hour:0,m=valid ? t.minute:0;
    if(valid!=d->clock_valid || h!=d->hour || m!=d->minute)damage((struct gfx_rect){(int32_t)d->width-208,0,208,24});
    desk_clock(d,valid,h,m);d->layout=keyboard_get_layout();session.last_clock=hal_time_ticks();
}
static struct gui_message reply(uint64_t window,uint32_t kind) { struct gui_message m={.minor=1,.opcode=GUI_EVENT_DESKTOP,.flags=GUI_MESSAGE_EVENT,.bytes=64,.epoch=session.service.server.epoch,.object=window};m.data[0]=(int32_t)kind;return m; }
static int32_t clamp(uint64_t n) { return n>INT32_MAX ? INT32_MAX:(int32_t)n; }
static void request(const struct gui_packet *packet) {
    const struct gui_message *m=&packet->message;const struct wm_window *w=wm_find(&session.service.manager,m->object);
    if(!packet->sender || !w || w->endpoint!=packet->sender)return;
    struct gui_message capacity={.minor=1,.opcode=GUI_SERVER_CAPACITY,.bytes=64,.request_id=1,.epoch=session.service.server.epoch,.object=packet->sender};
    unsigned int needed=m->data[0]==DESKTOP_QUERY ? 3:2;if(gui_ipc_send(session.service.server.handle,&capacity)<(int64_t)needed)return;
    if(m->data[0]==DESKTOP_APPLY) {
        struct gui_message result=reply(w->id,DESKTOP_RESULT);
        if(!desk_can_apply(&session.ui,w->pid))result.data[1]=-USER_EACCES;
        else {
            struct desktop_preferences p={(uint32_t)m->data[1],(uint32_t)m->data[2],(uint32_t)m->data[3],(uint32_t)m->data[4]};
            result.data[1]=(int32_t)settings_desktop_update(&p,(enum locale_id)m->data[5]);result.data[2]=1;
            (void)desk_preferences(&session.ui,&p,(uint32_t)m->data[5]);
            (void)comp_configure(&session.compositor,(struct comp_config){p.animations!=0,true,p.duration_ms,ANIM_SMOOTH,COMP_GENIE},hal_time_monotonic_ns());
            damage((struct gfx_rect){0,0,session.ui.width,session.ui.height});
            serial_write("Desktop preferences:");number(" saved=",result.data[1]==VFS_OK);number(" error=",result.data[1]);number(" generation=",settings_current()->generation);serial_write("\n");
        }
        (void)gui_ipc_send(packet->sender,&result);
    }
    const struct desktop_preferences *p=&session.ui.preferences;struct gui_message prefs=reply(w->id,DESKTOP_PREFS);
    prefs.data[1]=(int32_t)p->wallpaper;prefs.data[2]=(int32_t)p->animations;prefs.data[3]=(int32_t)p->duration_ms;prefs.data[4]=(int32_t)p->magnify;prefs.data[5]=(int32_t)session.ui.locale;(void)gui_ipc_send(packet->sender,&prefs);
    if(m->data[0]!=DESKTOP_QUERY)return;
    struct pmm_stats ram;pmm_get_stats(&ram);size_t count=process_snapshot(session.processes,PROCESS_MAX);
    struct gui_message info=reply(w->id,DESKTOP_INFO);info.data[1]=clamp(ram.total_pages/256);info.data[2]=clamp(ram.free_pages/256);info.data[3]=(int32_t)count;info.data[4]=clamp(hal_time_ticks()/HAL_TIME_HZ);info.data[5]=clamp(process_current_pid());(void)gui_ipc_send(packet->sender,&info);
    struct hal_calendar_time t;bool valid=hal_calendar_read(&t);struct gui_message clock=reply(w->id,DESKTOP_CLOCK);clock.data[1]=valid ? t.hour:0;clock.data[2]=valid ? t.minute:0;clock.data[3]=valid ? t.second:0;clock.data[4]=valid;clock.data[5]=(int32_t)session.ui.locale;(void)gui_ipc_send(packet->sender,&clock);
}
static void entry(void *unused) {
    (void)unused;uint32_t width=(uint32_t)session.display.width,height=(uint32_t)session.display.height;
    session.scratch=process_map_pages(session.pages,VMM_WRITE);if(!session.scratch)goto fail;
    if(gfx_present_kernel_init(&session.presenter,&session.display,30)!=GFX_PRESENT_OK)goto fail;
    (void)gfx_present_configure(&session.presenter.presenter,30,GFX_QUALITY_MEDIUM,true);
    const struct terminal_settings *settings=settings_current();
    if(!desk_init(&session.ui,width,height,&settings->desktop,(uint32_t)i18n_locale()))goto fail;
    if(!comp_init(&session.compositor,width,height,session.scratch,session.pages*HAL_PAGE_SIZE,*graphics_surface_provider(),NULL,(struct comp_config){settings->desktop.animations!=0,true,settings->desktop.duration_ms,ANIM_SMOOTH,COMP_GENIE}))goto fail;
    comp_background(&session.compositor,desk_background,&session.ui);
    if(gui_ipc_start(process_current_pid()) || gui_ipc_open(&session.service.server))goto fail;
    session.server=true;struct gui_connection server=session.service.server;
    if(!wm_service_init(&session.service,server,(struct gfx_rect){0,DESK_TOP,width,height-DESK_TOP-DESK_BOTTOM},send_message,NULL))goto fail;
    if(!mouse_set_bounds(width,height) || !gfx_cursor_init(&session.cursor,width,height))goto fail;
    struct mouse_info mouse;mouse_snapshot(&mouse);(void)gfx_cursor_move(&session.cursor,mouse.x,mouse.y,mouse.buttons);(void)gfx_cursor_show(&session.cursor,true);
    session.start=hal_time_ticks();calendar();if(!render())goto fail;snapshot();
    while(!session.exit) {
        struct mouse_event discard;while(mouse_read(&discard)) {}
        struct gui_packet packet;bool moving=desk_animating(&session.ui) || session.compositor.stats.active;
        int64_t result=gui_ipc_receive(server.handle,&packet,moving ? 20:1000);
        if(hal_time_ticks()-session.last_clock>=HAL_TIME_HZ) { calendar();collect_apps(); }
        if(boot_option("selftest=desktop") && hal_time_ticks()-session.start>30000){session.failed=true;break;}
        if(result==-USER_ETIMEDOUT || result==-USER_EAGAIN) { if(!render())goto fail;if(moving)snapshot();continue; }
        if(result)goto fail;
        enum desk_menu menu=session.ui.menu;struct gfx_rect previous_popup=desk_popup(&session.ui);uint32_t selection=session.ui.selection;int hovered=desk_hover(&session.ui);bool consumed=false;struct desk_action a={0};
        if(!packet.sender && packet.message.opcode==GUI_EVENT_KEY) {
            if(packet.message.data[0]==0x57 && packet.message.data[5] && boot_option("selftest=desktop"))process_exit(-11);
            consumed=desk_key(&session.ui,(uint32_t)packet.message.data[0],(uint32_t)packet.message.data[2],packet.message.data[5]!=0,&a);
        }else if(!packet.sender && (packet.message.opcode==GUI_EVENT_MOVE || packet.message.opcode==GUI_EVENT_BUTTON)) {
            const struct gui_message *m=&packet.message;uint8_t buttons=(uint8_t)m->data[m->opcode==GUI_EVENT_MOVE ? 4:2];
            (void)gfx_cursor_move(&session.cursor,m->data[0],m->data[1],buttons);
            if(m->data[5]&7) { desk_cancel_input(&session.ui);wm_cancel_pointer(&session.service.manager); }
            else consumed=desk_pointer(&session.ui,m->data[0],m->data[1],buttons,!wm_hit_test(&session.service.manager,m->data[0],m->data[1]).id,hal_time_monotonic_ns(),&a);
        }
        if(!packet.sender && packet.message.opcode==GUI_EVENT_LOST)desk_cancel_input(&session.ui);
        if(hovered!=desk_hover(&session.ui))damage(dock_damage());
        if(menu!=session.ui.menu || selection!=session.ui.selection) { menu_damage(previous_popup);menu_damage(desk_popup(&session.ui)); }
        if(consumed) { wm_cancel_pointer(&session.service.manager);action(a); }
        else if(packet.sender && packet.message.opcode==GUI_REQUEST_DESKTOP)request(&packet);
        else if(!packet.sender && packet.message.opcode==GUI_EVENT_SURFACE) {
            uint64_t handle=(uint32_t)packet.message.data[0]|(uint64_t)(uint32_t)packet.message.data[1]<<32;
            if(!comp_sync(&session.compositor,&session.service.manager,hal_time_monotonic_ns()))goto fail;
            if(wm_find(&session.service.manager,packet.message.object)) { if(handle)(void)comp_bind(&session.compositor,packet.message.object,handle,hal_time_monotonic_ns());else comp_unbind(&session.compositor,packet.message.object); }
        }else {
            result=wm_service_packet(&session.service,&packet);
            if(result==-USER_ENOTCONN)goto fail;
            if(result && result!=-USER_EAGAIN && result!=-USER_EACCES && result!=-USER_EINVAL && result!=-USER_ENOSPC)goto fail;
            if(session.ui.menu==DESK_WINDOWS)menu_damage(desk_popup(&session.ui));
        }
        if(!render())goto fail;
        snapshot();
    }
    goto cleanup;
fail:session.failed=true;
cleanup:
    comp_destroy(&session.compositor);
    for(unsigned int i=0;i<4;++i)if(session.ui.pids[i]) { (void)process_kill(session.ui.pids[i],-9);int status;(void)process_wait(session.ui.pids[i],&status);session.ui.pids[i]=0; }
    if(session.server)(void)gui_ipc_close(session.service.server.handle);
    if(session.presenter.owner)(void)gfx_present_kernel_destroy(&session.presenter);
    if(session.scratch)(void)process_resource_release(session.scratch);
    graphics_surfaces_collect();process_exit(session.failed ? -1:0);
}
void desktop_run(const struct video_mode *mode) {
    if(process_current_pid()!=1 || !mode || mode->surface.width<640 || mode->surface.height<480 || mode->surface.width>1920 || mode->surface.height>1080)return;
    settings_boot();memset(&session,0,sizeof session);
    if(!gfx_surface_from_text(&session.display,&mode->surface))return;
    size_t bytes=session.display.width*session.display.height*4;session.pages=(bytes+HAL_PAGE_SIZE-1)/HAL_PAGE_SIZE;
    struct pmm_stats before,after;struct heap_stats heap_before,heap_after;struct vfs_stats vfs_before,vfs_after;
    pmm_get_stats(&before);heap_get_stats(&heap_before);vfs_get_stats(&vfs_before);if(before.free_pages<8192+session.pages*4)return;
    session.saved=process_map_pages(session.pages,VMM_WRITE);if(!session.saved)return;
    for(size_t y=0;y<session.display.height;++y)memcpy(session.saved+y*session.display.width*4,session.display.pixels+y*session.display.pitch,session.display.width*4);
    mouse_snapshot(&session.mouse);console_set_graphics(true);session.pid=process_create("desktop",entry,NULL);
    int status=-1;if(session.pid)(void)process_wait(session.pid,&status);
    /* Dead desktop children are adopted by PID 1; keep the parent's saved
     * screen independent of the child's resource lifetime. */
    for(unsigned int i=0;i<4;++i)if(session.ui.pids[i]) { (void)process_kill(session.ui.pids[i],-9);int child;(void)process_wait(session.ui.pids[i],&child); }
    graphics_surfaces_collect();bool restored=true;
    for(size_t y=0;y<session.display.height;++y) { uint8_t *p=session.display.pixels+y*session.display.pitch;memcpy(p,session.saved+y*session.display.width*4,session.display.width*4);restored&=!memcmp(p,session.saved+y*session.display.width*4,session.display.width*4); }
    (void)process_resource_release(session.saved);(void)mouse_set_bounds(session.mouse.width,session.mouse.height);console_set_graphics(false);pmm_get_stats(&after);heap_get_stats(&heap_after);vfs_get_stats(&vfs_after);
    serial_write("Desktop done:");number(" restored=",restored);number(" pid=",session.pid);number(" status=",status<0 ? (uint64_t)-(int64_t)status:(uint64_t)status);number(" negative=",status<0);number(" failed=",session.failed);number(" pmm_before=",before.allocated_pages);number(" pmm_after=",after.allocated_pages);number(" heap_before=",heap_before.requested_bytes);number(" heap_after=",heap_after.requested_bytes);number(" fds_before=",vfs_before.descriptors);number(" fds_after=",vfs_after.descriptors);number(" surfaces=",graphics_surfaces_bytes());serial_write("\n");
    if(status==0 && !session.failed) { if(session.exit==DESK_SHUTDOWN)(void)power_shutdown();else if(session.exit==DESK_REBOOT)(void)power_reboot(); }
}
