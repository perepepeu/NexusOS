#include <keyboard.h>
#include <keyboard_core.h>
#include <ps2.h>
#include <ps2_controller.h>
#include <interrupts.h>
#include <io.h>
#include <hal/atomic.h>
#include <log.h>
#include <panic.h>
#include <process.h>
#include <gui_ipc.h>

enum { QUEUE_SIZE = 64 };
static struct key_event queue[QUEUE_SIZE];
static volatile unsigned int head, tail, dropped;
static struct keyboard_scan scan;
static struct keyboard_layout_state layout;
static struct keyboard_text text;

static bool ready, irq_registered;
static void ps2_interrupt(unsigned int line, void *context) {
    (void)line; (void)context; keyboard_irq();
}
bool keyboard_ready(void) { return ready; }
static hal_device_id device;
static void keyboard_byte(void *,uint8_t,enum hal_device_error);
enum hal_device_error keyboard_driver_init(void) {
    uint64_t flags = irq_save();
    ready = false;
    if(!device)device=hal_device_register("keyboard0",HAL_DEVICE_INPUT,HAL_DEVICE_PLATFORM);
    if(!device) { irq_restore(flags);return HAL_DEVICE_NO_SPACE; }
    (void)hal_device_set_state(device,HAL_DEVICE_INITIALIZING,HAL_DEVICE_OK);
    if (!hal_irq_mask(1, true)) { (void)hal_device_set_state(device,HAL_DEVICE_FAILED,HAL_DEVICE_CONTEXT);irq_restore(flags); return HAL_DEVICE_CONTEXT; }
    head = tail = dropped = 0;
    scan=(struct keyboard_scan){0};
    layout=(struct keyboard_layout_state){.layout=KEYBOARD_US};
    text=(struct keyboard_text){0};
    (void)ps2_bind(PS2_KEYBOARD,keyboard_byte,NULL);
    enum hal_device_error error=ps2_keyboard_start();
    bool ok=error==HAL_DEVICE_OK;
    if (ok && !irq_registered) {
        ok = hal_irq_register(1, ps2_interrupt, 0); irq_registered = ok;
    }
    if (ok) ok = hal_irq_mask(1, false);
    ready = ok;
    if(!ok && error==HAL_DEVICE_OK)error=HAL_DEVICE_BUSY;
    (void)hal_device_set_state(device,ok ? HAL_DEVICE_READY:error==HAL_DEVICE_NO_DEVICE ? HAL_DEVICE_UNAVAILABLE:HAL_DEVICE_FAILED,error);
    irq_restore(flags);
    if (ok) log_info("keyboard", "PS/2 pronto: IRQ1, scancodes set 1, layout US.");
    else log_warn("keyboard", "PS/2 indisponivel ou sem ACK; IRQ1 permanece mascarada.");
    return error;
}
bool keyboard_init(void) { return keyboard_driver_init()==HAL_DEVICE_OK; }

static void decode(uint8_t byte) {
    struct key_event event;
    if(!keyboard_scan_decode(&scan,byte,&event)) return;
    if (gui_input_active()) { keyboard_layout_apply(&layout,&event);gui_input_key(&event);return; }
    unsigned int next = (head + 1) % QUEUE_SIZE;
    if (next == tail) { ++dropped; layout.dead=0; return; }
    keyboard_layout_apply(&layout,&event);
    queue[head]=event;
    hal_compiler_barrier();
    head = next;
}

static void keyboard_byte(void *context,uint8_t byte,enum hal_device_error error) {
    (void)context;
    if(error!=HAL_DEVICE_OK) { scan.extended=false;scan.pause_bytes=0;layout.dead=0;++dropped;return; }
    decode(byte);
    if (head!=tail) process_keyboard_wake();
}
void keyboard_poll(void) { uint64_t flags=irq_save();ps2_poll();irq_restore(flags); }
void keyboard_irq(void) { keyboard_poll(); }

bool keyboard_read(struct key_event *event) {
    if (!event) return false;
    uint64_t flags = irq_save();
    bool available = head != tail;
    if (available) { *event = queue[tail]; tail = (tail + 1) % QUEUE_SIZE; }
    irq_restore(flags);
    return available;
}

void keyboard_wait(struct key_event *event) {
    KASSERT(event);
    for (;;) {
        process_yield();
        KASSERT(hal_interrupts_enabled());
        hal_interrupt_state_t flags = hal_interrupt_save();
        if (keyboard_read(event)) { irq_restore(flags); return; }
        if (process_keyboard_block()) { irq_restore(flags); continue; }
        /* STI e HLT adjacentes eliminam a janela de perda de wakeup. */
        hal_enable_and_wait();
    }
}

unsigned int keyboard_dropped(void) { return dropped; }
bool keyboard_set_layout(enum keyboard_layout selected) {
    if(selected!=KEYBOARD_US && selected!=KEYBOARD_ABNT2) return false;
    uint64_t flags=irq_save(); layout=(struct keyboard_layout_state){.layout=selected}; text=(struct keyboard_text){0}; irq_restore(flags); return true;
}
enum keyboard_layout keyboard_get_layout(void) { uint64_t flags=irq_save(); enum keyboard_layout selected=layout.layout; irq_restore(flags); return selected; }
void keyboard_cancel_composition(void) { uint64_t flags=irq_save(); layout.dead=0; text=(struct keyboard_text){0}; irq_restore(flags); }
bool keyboard_read_byte(uint8_t *out) {
    if(!out) return false;
    uint64_t flags=irq_save(); bool available=keyboard_text_take(&text,out);
    struct key_event e;
    while(!available && keyboard_read(&e))
        if(keyboard_text_event(&text,&e)) available=keyboard_text_take(&text,out);
    irq_restore(flags); return available;
}
void keyboard_wait_byte(uint8_t *out) {
    KASSERT(out);
    for(;;) {
        process_yield(); KASSERT(hal_interrupts_enabled());hal_interrupt_state_t flags=hal_interrupt_save();
        if(keyboard_read_byte(out)) { irq_restore(flags); return; }
        if(process_keyboard_block()) { irq_restore(flags); continue; }
        hal_enable_and_wait();
    }
}
