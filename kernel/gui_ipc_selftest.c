#include <gui_ipc.h>
#include <graphics_present_kernel.h>
#include <programs.h>
#include <process.h>
#include <pmm.h>
#include <heap.h>
#include <panic.h>
#include <log.h>
#include <hal/time.h>
static uint8_t output[64*48*4];
static volatile bool stop;
static unsigned int frames;
static struct gfx_present_kernel animation;
static void animate(void *unused) {
    (void)unused;
    while (!stop) {
        struct gfx_frame frame;KASSERT(gfx_frame_begin(&animation.presenter,&frame)==GFX_PRESENT_OK);
        KASSERT(gfx_frame_region(&frame,(struct gfx_rect){0,0,64,48}));KASSERT(gfx_clear(&frame.canvas,0xff1b1e23));
        KASSERT(gfx_round_rect(&frame.canvas,(struct gfx_rect){(int32_t)(frames%40),12,20,20},4,0xff80b8d9,true,true));
        KASSERT(gfx_frame_end(&frame)==GFX_PRESENT_OK);uint64_t wait=0;
        enum gfx_present_result result=gfx_present(&animation.presenter,&wait);
        if (result==GFX_PRESENT_DEFERRED) { KASSERT(gfx_present_kernel_wait(&animation)==GFX_PRESENT_OK);result=gfx_present(&animation.presenter,&wait); }
        KASSERT(result==GFX_PRESENT_OK);++frames;process_sleep(2);
    }
}
static void send_event(uint64_t endpoint,uint64_t epoch,uint64_t object,uint16_t opcode,int32_t a,int32_t b) {
    struct gui_message m=gui_message_new(opcode,epoch,object);m.data[0]=a;m.data[1]=b;KASSERT(!gui_ipc_send(endpoint,&m));
}
static void blocked_client(void *unused) {
    (void)unused;struct gui_connection c;KASSERT(!gui_ipc_open(&c));
    struct gui_message m=gui_message_new(GUI_REQUEST_CREATE,c.epoch,0);m.request_id=1;m.data[0]=100;m.data[1]=100;KASSERT(!gui_ipc_send(c.handle,&m));
    struct gui_packet p;(void)gui_ipc_receive(c.handle,&p,GUI_IPC_WAIT_FOREVER);KASSERT(false);
}
static void sleeping_server(void *unused) { (void)unused;for (;;) process_sleep(100); }
static uint64_t doomed;
static void kill_server(void *unused) { (void)unused;process_sleep(3);KASSERT(process_kill(doomed,-9)); }
void gui_ipc_selftest(void) {
    struct pmm_stats before,after;struct heap_stats hb,ha;pmm_get_stats(&before);heap_get_stats(&hb);
    KASSERT(!gui_input_active());const struct boot_program *program=programs_find("ipc-probe");KASSERT(program && program->validation==ELF64_OK);
    KASSERT(!gui_ipc_start(process_current_pid()));struct gui_connection server;KASSERT(!gui_ipc_open(&server));
    struct gfx_surface surface={output,sizeof output,64,48,256,GFX_XRGB8888};KASSERT(gfx_present_kernel_init(&animation,&surface,30)==GFX_PRESENT_OK);
    stop=false;frames=0;uint64_t animator=thread_create("ipc-animation",animate,NULL);KASSERT(animator);
    uint64_t pids[2];for (unsigned int i=0;i<2;++i) { pids[i]=process_create_elf("ipc-probe",program->image,program->bytes,NULL);KASSERT(pids[i]); }
    uint64_t handles[2]={0},windows[2]={0};bool pending[2]={false},focused=false;unsigned int closed=0,requests=0,ready=0;
    uint64_t started=hal_time_ticks();
    while (closed<2) {
        KASSERT(hal_time_ticks()-started<3000);struct gui_packet p;int64_t result=gui_ipc_receive(server.handle,&p,1000);
        KASSERT(result==0);if (p.message.opcode==GUI_EVENT_DISCONNECTED) { ++closed;continue; }
        ++requests;unsigned int n=handles[0]==p.sender || !handles[0] ? 0:1;if (!handles[n]) handles[n]=p.sender;
        KASSERT(handles[n]==p.sender);
        if (p.message.opcode==GUI_REQUEST_CREATE) {
            send_event(p.sender,server.epoch,0,GUI_EVENT_CREATED,320,200);
            /* IDs are assigned by the broker. Query no client memory: the
             * next request carries its checked owned object capability. */
        } else {
            windows[n]=p.message.object;
            if (p.message.request_id==2) send_event(p.sender,server.epoch,windows[n],GUI_EVENT_RESIZED,640,480);
            else if (p.message.request_id<=5) {
                uint16_t op=p.message.request_id==3 ? GUI_EVENT_MINIMIZED:p.message.request_id==4 ? GUI_EVENT_MAXIMIZED:GUI_EVENT_RESTORED;
                send_event(p.sender,server.epoch,windows[n],op,0,0);
            } else if (p.message.request_id==6) pending[n]=true;
            else {
                KASSERT(p.message.request_id==7);send_event(p.sender,server.epoch,windows[n],GUI_EVENT_FOCUS,0,0);
                send_event(p.sender,server.epoch,windows[n],GUI_EVENT_CLOSED,0,0);focused=false;
            }
        }
        for (unsigned int i=0;i<2 && !focused;++i) if (pending[i]) {
            pending[i]=false;focused=true;send_event(handles[i],server.epoch,windows[i],GUI_EVENT_FOCUS,1,0);
            log_info("test","GUI IPC input ready: client=%u window=%llu.",++ready,(unsigned long long)windows[i]);
        }
    }
    for (unsigned int i=0;i<2;++i) { int status=-1;KASSERT(process_wait(pids[i],&status) && status==0); }
    KASSERT(requests==14 && ready==2);
    uint64_t victim=process_create("ipc-doomed",blocked_client,NULL);KASSERT(victim);struct gui_packet packet;
    KASSERT(!gui_ipc_receive(server.handle,&packet,1000));process_sleep(2);
    struct thread_info tasks[THREAD_MAX];size_t count=thread_snapshot(tasks,THREAD_MAX);bool blocked=false;
    for (size_t i=0;i<count;++i) if (tasks[i].pid==victim) blocked=tasks[i].state==PROCESS_BLOCKED && tasks[i].blocked_on==PROCESS_BLOCK_EVENT;
    KASSERT(blocked && process_kill(victim,-9));int status;KASSERT(process_wait(victim,&status) && status==-9);
    KASSERT(!gui_ipc_receive(server.handle,&packet,1000) && packet.message.opcode==GUI_EVENT_DISCONNECTED);
    KASSERT(!gui_ipc_close(server.handle) && !gui_input_active());
    doomed=process_create("ipc-server",sleeping_server,NULL);KASSERT(doomed && !gui_ipc_start(doomed));
    struct gui_connection client;KASSERT(!gui_ipc_open(&client));uint64_t killer=thread_create("ipc-killer",kill_server,NULL);KASSERT(killer);
    KASSERT(gui_ipc_receive(client.handle,&packet,GUI_IPC_WAIT_FOREVER)==-USER_ENOTCONN);
    KASSERT(thread_join(killer,&status) && process_wait(doomed,&status) && status==-9);
    stop=true;KASSERT(thread_join(animator,&status));KASSERT(frames>=2 && gfx_present_kernel_destroy(&animation)==GFX_PRESENT_OK);
    pmm_get_stats(&after);heap_get_stats(&ha);
    KASSERT(before.allocated_pages==after.allocated_pages && before.free_pages==after.free_pages && hb.requested_bytes==ha.requested_bytes && hb.mapped_bytes==ha.mapped_bytes);
    log_info("test","GUI IPC: two Ring3 clients, 14 requests, physical key/move/button/wheel, timed/blocking wait, kill/disconnect and frames=%u OK.",frames);
    log_info("test","GUI IPC: PMM=%llu->%llu heap=%llu->%llu; queues cleared, input returned to terminal.",(unsigned long long)before.allocated_pages,(unsigned long long)after.allocated_pages,(unsigned long long)hb.requested_bytes,(unsigned long long)ha.requested_bytes);
}
