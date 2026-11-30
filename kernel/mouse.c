#include <mouse_core.h>
#include <ps2_mouse.h>
#include <ps2_controller.h>
#include <hal/interrupts.h>
#include <hal/time.h>
#include <log.h>
#include <gui_ipc.h>
static struct mouse_state state;
static struct ps2_mouse_decoder decoder;
static hal_device_id device;
static bool ready,registered;
static uint64_t irq_count;
static void mouse_byte(void *context,uint8_t byte,enum hal_device_error error) {
    (void)context;
    if (!ready) return;
    if (error!=HAL_DEVICE_OK) { ps2_mouse_decoder_error(&decoder);return; }
    struct mouse_sample sample;
    if (ps2_mouse_decode(&decoder,byte,hal_time_ticks(),&sample)) {
        if (mouse_core_submit(&state,sample,hal_time_monotonic_ns()) && gui_input_active()) {
            struct mouse_event event=state.queue[(state.head+state.count-1)%MOUSE_QUEUE_CAPACITY];
            /* Legacy-reader overflow does not mean the independent GUI tap
             * lost input. The GUI broker accounts for its own queue losses. */
            event.flags=sample.flags;gui_input_mouse(&event);
        }
    }
}
static void mouse_irq(unsigned int line,void *context) { (void)line;(void)context;++irq_count;ps2_poll(); }
enum hal_device_error mouse_driver_init(uint32_t width,uint32_t height) {
    uint64_t flags=hal_interrupt_save();
    if (ready) { hal_interrupt_restore(flags);return HAL_DEVICE_OK; }
    if (!device) device=hal_device_register("mouse0",HAL_DEVICE_INPUT,HAL_DEVICE_PLATFORM);
    if (!device) { hal_interrupt_restore(flags);return HAL_DEVICE_NO_SPACE; }
    (void)hal_device_set_state(device,HAL_DEVICE_INITIALIZING,HAL_DEVICE_OK);
    enum hal_device_error e=hal_irq_mask(12,true) ? HAL_DEVICE_OK:HAL_DEVICE_CONTEXT;
    if (e==HAL_DEVICE_OK && !mouse_core_init(&state,width,height)) e=HAL_DEVICE_RANGE;
    (void)ps2_bind(PS2_MOUSE,mouse_byte,NULL);uint8_t id=0;
    if (e==HAL_DEVICE_OK) e=ps2_mouse_start(&id);
    if (e==HAL_DEVICE_OK && !ps2_mouse_decoder_init(&decoder,id)) e=HAL_DEVICE_BAD_DATA;
    if (e==HAL_DEVICE_OK && !registered) { registered=hal_irq_register(12,mouse_irq,NULL);if (!registered) e=HAL_DEVICE_CONTEXT; }
    if (e==HAL_DEVICE_OK && !hal_irq_mask(12,false)) e=HAL_DEVICE_CONTEXT;
    ready=e==HAL_DEVICE_OK;
    if (!ready) { (void)hal_irq_mask(12,true);(void)ps2_port_disable(PS2_MOUSE); }
    (void)hal_device_set_state(device,ready ? HAL_DEVICE_READY:(e==HAL_DEVICE_NO_DEVICE || e==HAL_DEVICE_UNSUPPORTED) ? HAL_DEVICE_UNAVAILABLE:HAL_DEVICE_FAILED,e);
    hal_interrupt_restore(flags);
    if (ready) log_info("mouse","PS/2 pronto: IRQ12, protocolo=%u, wheel=%u.",(unsigned int)id,id!=0);
    else log_warn("mouse","PS/2 indisponivel: erro=%u; IRQ12 permanece mascarada.",(unsigned int)e);
    return e;
}
bool mouse_read(struct mouse_event *out) {
    uint64_t flags=hal_interrupt_save();bool result=ready && mouse_core_read(&state,out);hal_interrupt_restore(flags);return result;
}
bool mouse_set_bounds(uint32_t w,uint32_t h) {
    uint64_t flags=hal_interrupt_save();bool result=ready && mouse_core_bounds(&state,w,h,hal_time_monotonic_ns());hal_interrupt_restore(flags);return result;
}
void mouse_snapshot(struct mouse_info *out) {
    if (!out) return;
    uint64_t flags=hal_interrupt_save();
    *out=(struct mouse_info){.width=state.width,.height=state.height,.x=state.x,.y=state.y,.buttons=state.buttons,.protocol=decoder.id,
        .events=state.sequence,.dropped=state.dropped,.desync=decoder.desync,.overflow=decoder.overflow,.irq_count=irq_count,.ready=ready,.wheel=decoder.id!=0};
    hal_interrupt_restore(flags);
}
