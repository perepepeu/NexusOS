#include <keyboard.h>
#include <keyboard_core.h>
#include <interrupts.h>
#include <io.h>
#include <hal/atomic.h>
#include <log.h>
#include <panic.h>
#include <process.h>

enum { QUEUE_SIZE = 64, WAIT_LIMIT = 1000000 };
static struct key_event queue[QUEUE_SIZE];
static volatile unsigned int head, tail, dropped;
static struct keyboard_scan scan;
static struct keyboard_layout_state layout;
static struct keyboard_text text;

static bool wait_input(void) {
    for (unsigned int i = 0; i < WAIT_LIMIT; ++i) {
        if (!(inb(0x64) & 2)) return true;
        hal_cpu_relax();
    }
    return false;
}
static bool command(uint8_t value) {
    if (!wait_input()) return false;
    outb(0x64, value);
    return true;
}
static bool data(uint8_t value) {
    if (!wait_input()) return false;
    outb(0x60, value);
    return true;
}
static bool receive(uint8_t *value) {
    for (unsigned int i = 0; i < WAIT_LIMIT; ++i) {
        uint8_t status = inb(0x64);
        if (status & 1) {
            uint8_t byte = inb(0x60);
            if (status & 0xc0) return false;
            if (status & 0x20) continue;
            *value = byte;
            return true;
        }
        hal_cpu_relax();
    }
    return false;
}
static bool device_command(uint8_t value) {
    for (unsigned int attempt = 0; attempt < 3; ++attempt) {
        if (!data(value)) return false;
        for (unsigned int i = 0; i < 16; ++i) {
            uint8_t reply;
            if (!receive(&reply)) return false;
            if (reply == 0xfa) return true;
            if (reply == 0xfe) break;
            if (reply == 0xfc || reply == 0xfd) return false;
            /* Descarta teclas que ja estavam em transito antes do ACK. */
        }
    }
    return false;
}

static bool ready, irq_registered;
static void ps2_interrupt(unsigned int line, void *context) {
    (void)line; (void)context; keyboard_irq();
}
bool keyboard_ready(void) { return ready; }
bool keyboard_init(void) {
    uint64_t flags = irq_save();
    ready = false;
    if (!hal_irq_mask(1, true)) { irq_restore(flags); return false; }
    head = tail = dropped = 0;
    scan=(struct keyboard_scan){0};
    layout=(struct keyboard_layout_state){.layout=KEYBOARD_US};
    text=(struct keyboard_text){0};
    uint8_t config = 0;
    bool ok = command(0xad) && command(0xa7);
    for (unsigned int i = 0; i < 64 && (inb(0x64) & 1); ++i) (void)inb(0x60);
    ok = ok && command(0x20) && receive(&config);
    /* IRQs desligadas durante comandos; tradutor set 2 -> set 1 habilitado. */
    config = (config | 0x40) & ~0x03;
    ok = ok && command(0x60) && data(config) && command(0xae)
        && device_command(0xf5) && device_command(0xf0) && device_command(0x02)
        && device_command(0xf4);
    config = (config | 1) & ~0x10;
    ok = ok && command(0x60) && data(config);
    if (ok && !irq_registered) {
        ok = hal_irq_register(1, ps2_interrupt, 0); irq_registered = ok;
    }
    if (ok) ok = hal_irq_mask(1, false);
    ready = ok;
    irq_restore(flags);
    if (ok) log_info("keyboard", "PS/2 pronto: IRQ1, scancodes set 1, layout US.");
    else log_warn("keyboard", "PS/2 indisponivel ou sem ACK; IRQ1 permanece mascarada.");
    return ok;
}

static void decode(uint8_t byte) {
    struct key_event event;
    if(!keyboard_scan_decode(&scan,byte,&event)) return;
    unsigned int next = (head + 1) % QUEUE_SIZE;
    if (next == tail) { ++dropped; layout.dead=0; return; }
    keyboard_layout_apply(&layout,&event);
    queue[head]=event;
    hal_compiler_barrier();
    head = next;
}

void keyboard_poll(void) {
    for (unsigned int i = 0; i < 32; ++i) {
        uint8_t status = inb(0x64);
        if (!(status & 1)) break;
        uint8_t byte = inb(0x60);
        if (status & 0x20) continue;
        if (status & 0xc0) { scan.extended=false; scan.pause_bytes=0; layout.dead=0; ++dropped; continue; }
        decode(byte);
    }
}
void keyboard_irq(void) { keyboard_poll();if(head!=tail)process_keyboard_wake(); }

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
        uint64_t flags = irq_save();
        KASSERT(flags & (1u << 9));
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
        process_yield(); uint64_t flags=irq_save(); KASSERT(flags&(1u<<9));
        if(keyboard_read_byte(out)) { irq_restore(flags); return; }
        if(process_keyboard_block()) { irq_restore(flags); continue; }
        hal_enable_and_wait();
    }
}
