#include <gui_ipc.h>
#include <process.h>
#include <process_resources.h>
#include <hal/interrupts.h>
#include <hal/time.h>
#include <graphics_surfaces.h>
static struct gui_broker broker;
/* Permanent wait counter; never cleared while any thread can reference it. */
static struct process_event changed[GUI_IPC_CLIENTS+1];
static struct process_event *client_event(uint64_t handle) {
    for (size_t i=0;i<GUI_IPC_CLIENTS;++i) if (broker.clients[i].handle==handle && handle) return &changed[i];
    return &changed[GUI_IPC_CLIENTS];
}
static void notify_all(void) { for (size_t i=0;i<=GUI_IPC_CLIENTS;++i) process_event_notify_irq(&changed[i]); }
static void notify_input(void) {
    if (broker.capture_input) {
        process_event_notify_irq(&changed[GUI_IPC_CLIENTS]);
        for (size_t i=0;i<GUI_IPC_CLIENTS;++i) if (broker.clients[i].events.lost && !broker.clients[i].events.before_loss) process_event_notify_irq(&changed[i]);
        return;
    }
    for (size_t i=0;i<GUI_IPC_WINDOWS;++i) if (broker.windows[i].handle==broker.focus && broker.focus) {
        process_event_notify_irq(client_event(broker.windows[i].endpoint));return;
    }
}
int64_t gui_ipc_start(uint64_t server) {
    hal_interrupt_state_t flags=hal_interrupt_save();
    int64_t result=process_owner_alive(server) ? gui_core_start(&broker,server):-USER_EINVAL;
    if (!result) notify_all();
    hal_interrupt_restore(flags);return result;
}
int64_t gui_ipc_open(struct gui_connection *out) {
    if (!out) return -USER_EINVAL;
    hal_interrupt_state_t flags=hal_interrupt_save();int64_t handle=gui_core_open(&broker,process_current_pid());
    if (handle>0) *out=(struct gui_connection){(uint64_t)handle,broker.epoch};
    hal_interrupt_restore(flags);return handle<0 ? handle:0;
}
int64_t gui_ipc_send(uint64_t handle,const struct gui_message *message) {
    hal_interrupt_state_t flags=hal_interrupt_save();uint64_t focused=broker.focus;bool captured=broker.capture_input;
    int64_t result=gui_core_send(&broker,process_current_pid(),handle,message,hal_time_monotonic_ns());
    if (!result) process_event_notify_irq(process_current_pid()==broker.server ? client_event(handle):&changed[GUI_IPC_CLIENTS]);
    if (process_current_pid()==broker.server && handle==broker.server_handle && message) {
        if (message->opcode==GUI_SERVER_ALLOCATE && result>0) process_event_notify_irq(client_event(message->object));
        if (message->opcode==GUI_SERVER_ROUTE && (result==0 || result==-USER_EAGAIN))
            for (size_t i=0;i<GUI_IPC_WINDOWS;++i) if (broker.windows[i].handle==message->object) process_event_notify_irq(client_event(broker.windows[i].endpoint));
    }
    if ((focused && !broker.focus) || captured!=broker.capture_input) keyboard_cancel_composition();
    if (!result && message && message->opcode==GUI_EVENT_CLOSED) graphics_surfaces_retire_window(message->object);
    hal_interrupt_restore(flags);return result;
}
int64_t gui_ipc_receive(uint64_t handle,struct gui_packet *out,uint64_t timeout_ms) {
    if (!out || (timeout_ms!=GUI_IPC_WAIT_FOREVER && timeout_ms>60000)) return -USER_EINVAL;
    uint64_t start=hal_time_ticks(),ticks=timeout_ms==GUI_IPC_WAIT_FOREVER ? 0:hal_time_ms_to_ticks_ceil(timeout_ms)+1;
    for (;;) {
        hal_interrupt_state_t flags=hal_interrupt_save();struct process_event *event=client_event(handle);uint64_t sequence=event->sequence;
        int64_t result=gui_core_receive(&broker,process_current_pid(),handle,out);
        hal_interrupt_restore(flags);
        if (result!=-USER_EAGAIN || !timeout_ms) return result;
        uint64_t elapsed=hal_time_ticks()-start;
        if (ticks && elapsed>=ticks) return -USER_ETIMEDOUT;
        if (!process_event_wait_timeout(event,sequence,ticks ? ticks-elapsed:0)) return -USER_EBUSY;
    }
}
int64_t gui_ipc_close(uint64_t handle) {
    hal_interrupt_state_t flags=hal_interrupt_save();uint64_t focused=broker.focus;bool captured=broker.capture_input;
    bool server=broker.server==process_current_pid();
    int64_t result=gui_core_close(&broker,process_current_pid(),handle);
    if (!result) { if (server) graphics_surfaces_end_session();else graphics_surfaces_retire_owner(process_current_pid()); }
    if (!result) notify_all();
    if ((focused && !broker.focus) || (captured && !broker.capture_input)) keyboard_cancel_composition();
    hal_interrupt_restore(flags);return result;
}
void gui_ipc_reap(uint64_t owner) {
    hal_interrupt_state_t flags=hal_interrupt_save();bool owned=broker.server==owner;uint64_t focused=broker.focus;bool captured=broker.capture_input;
    for (size_t i=0;i<GUI_IPC_CLIENTS;++i) owned|=broker.clients[i].owner==owner;
    if (owned && owner) { if (broker.server==owner) graphics_surfaces_end_session();gui_core_reap(&broker,owner);notify_all(); }
    if ((focused && !broker.focus) || (captured && !broker.capture_input)) keyboard_cancel_composition();
    hal_interrupt_restore(flags);
}
bool gui_input_active(void) { return broker.server && (broker.focus || broker.capture_input); }
void gui_input_key(const struct key_event *key) {
    hal_interrupt_state_t flags=hal_interrupt_save();struct gui_message m=gui_message_new(GUI_EVENT_KEY,0,0);
    m.data[0]=key->keycode;m.data[1]=key->action;m.data[2]=key->modifiers;m.data[3]=(int32_t)key->character;m.data[4]=(int32_t)key->extra;m.data[5]=key->pressed;
    if (gui_core_input(&broker,&m,hal_time_monotonic_ns())) notify_input();
    hal_interrupt_restore(flags);
}
void gui_input_mouse(const struct mouse_event *mouse) {
    hal_interrupt_state_t flags=hal_interrupt_save();bool submitted=false;
    struct gui_message m=gui_message_new(GUI_EVENT_MOVE,0,0);m.data[0]=mouse->x;m.data[1]=mouse->y;
    m.data[2]=mouse->dx;m.data[3]=mouse->dy;m.data[4]=mouse->buttons;m.data[5]=mouse->flags;
    if (mouse->dx || mouse->dy || mouse->flags) submitted|=gui_core_input(&broker,&m,mouse->timestamp_ns);
    if (mouse->changed) { m.opcode=GUI_EVENT_BUTTON;m.data[2]=mouse->buttons;m.data[3]=mouse->changed;m.data[4]=0;submitted|=gui_core_input(&broker,&m,mouse->timestamp_ns); }
    if (mouse->wheel) { m.opcode=GUI_EVENT_SCROLL;m.data[2]=mouse->wheel;m.data[3]=mouse->buttons;m.data[4]=0;submitted|=gui_core_input(&broker,&m,mouse->timestamp_ns); }
    if (submitted) notify_input();
    hal_interrupt_restore(flags);
}
int64_t sys_gui_open(struct address_space *space,uint64_t out,uint64_t bytes) {
    if (bytes!=sizeof(struct gui_connection)) return -USER_EINVAL;
    if (!hal_memory_user_check(space,out,bytes,true)) return -USER_EFAULT;
    struct gui_connection connection;int64_t result=gui_ipc_open(&connection);
    if (!result && !hal_memory_user_copy(space,out,&connection,sizeof connection,true)) return -USER_EFAULT;
    return result;
}
int64_t sys_gui_send(struct address_space *space,uint64_t handle,uint64_t data,uint64_t bytes) {
    if (bytes!=sizeof(struct gui_message)) return -USER_EINVAL;
    struct gui_message message;if (!hal_memory_user_copy(space,data,&message,sizeof message,false)) return -USER_EFAULT;
    return gui_ipc_send(handle,&message);
}
int64_t sys_gui_receive(struct address_space *space,uint64_t handle,uint64_t data,uint64_t timeout) {
    if (!hal_memory_user_check(space,data,sizeof(struct gui_packet),true)) return -USER_EFAULT;
    struct gui_packet packet;int64_t result=gui_ipc_receive(handle,&packet,timeout);
    if (!result && !hal_memory_user_copy(space,data,&packet,sizeof packet,true)) return -USER_EFAULT;
    return result;
}
int64_t sys_gui_close(uint64_t handle) { return gui_ipc_close(handle); }
int64_t gui_ipc_surface_room(uint64_t owner,uint64_t window) { return gui_core_surface_room(&broker,owner,window); }
int64_t gui_ipc_surface_event(uint64_t owner,uint64_t window,uint64_t handle,uint64_t generation,uint32_t width,uint32_t height) {
    int64_t result=gui_core_surface_event(&broker,owner,window,handle,generation,width,height,hal_time_monotonic_ns());
    if (!result) process_event_notify_irq(&changed[GUI_IPC_CLIENTS]);
    return result;
}
