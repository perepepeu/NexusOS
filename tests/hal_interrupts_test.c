#include <hal/irq_controller.h>
#include <arch/interrupts.h>
#include <platform/interrupt_controller.h>
#include <log.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

static bool enabled = true, accepted = true, mask_failure;
static unsigned int begins, ends, masks, calls, order;
void hal_interrupt_enable(void) { enabled = true; }
void hal_interrupt_disable(void) { enabled = false; }
bool hal_interrupts_enabled(void) { return enabled; }
hal_interrupt_state_t hal_interrupt_save(void) {
    bool saved = enabled; enabled = false; return saved ? 512:0;
}
void hal_interrupt_restore(hal_interrupt_state_t state) { enabled = (state & 512) != 0; }
static bool begin(void *context, unsigned int line) {
    assert(context == &calls && line < 16 && !enabled);
    ++begins; order = order * 10 + 1; return accepted;
}
static void end(void *context, unsigned int line) {
    assert(context == &calls && line < 16 && !enabled);
    ++ends; order = order * 10 + 3;
}
static bool mask(void *context, unsigned int line, bool masked) {
    (void)masked; assert(context == &calls && line < 16 && !enabled);
    ++masks; return !mask_failure;
}
static void handler(unsigned int line, void *context) {
    assert(line == 4 && context == &calls && !enabled);
    ++calls; order = order * 10 + 2;
    assert(!hal_irq_unregister(line, handler, context));
    assert(!hal_irq_register(5, handler, context));
}
static void registry(void) {
    struct hal_irq_controller controller = {16, begin, end, mask, &calls};
    assert(!hal_irq_count() && !hal_irq_register(0, handler, &calls));
    assert(enabled && !hal_irq_mask(0, true));
    assert(!hal_irq_controller_install(&controller)); /* Requires masked CPU. */
    enabled = false;
    assert(!hal_irq_controller_install(NULL));
    struct hal_irq_controller bad = controller;
    bad.line_count = 0; assert(!hal_irq_controller_install(&bad));
    bad.line_count = HAL_IRQ_CAPACITY + 1; assert(!hal_irq_controller_install(&bad));
    bad = controller; bad.end = NULL; assert(!hal_irq_controller_install(&bad));
    assert(hal_irq_controller_install(&controller) && hal_irq_count() == 16);
    assert(!hal_irq_controller_install(&controller));
    enabled = true;
    assert(!hal_irq_register(16, handler, &calls) && enabled);
    assert(!hal_irq_register(4, NULL, &calls) && enabled);
    assert(hal_irq_register(4, handler, &calls) && enabled);
    assert(!hal_irq_register(4, handler, &calls));
    assert(!hal_irq_dispatch(4) && begins == 0 && enabled);
    assert(!hal_irq_unregister(4, handler, NULL) && masks == 0);
    assert(hal_irq_mask(4, false) && masks == 1 && enabled);
    enabled = false;
    order = 0; assert(hal_irq_dispatch(4) && order == 123 && calls == 1 && ends == 1);
    assert(!enabled && !hal_irq_dispatch(16));
    accepted = false;
    order = 0; assert(!hal_irq_dispatch(4) && order == 1 && calls == 1 && ends == 1);
    accepted = true;
    mask_failure = true;
    assert(!hal_irq_unregister(4, handler, &calls) && !enabled);
    order = 0; assert(hal_irq_dispatch(4) && order == 123 && calls == 2);
    mask_failure = false;
    enabled = true;
    assert(hal_irq_unregister(4, handler, &calls) && enabled);
    assert(!hal_irq_unregister(4, handler, &calls));
    enabled = false;
    order = 0; assert(hal_irq_dispatch(4) && order == 13 && calls == 2);
    assert(hal_irq_register(4, handler, &calls) && !enabled);
    assert(hal_irq_unregister(4, handler, &calls) && !enabled);
    puts("OK: IRQ ownership, bounds, registration during dispatch, spurious requests, EOI ordering and state restoration.");
}
static void faults(void) {
    struct interrupt_frame frame = {.cs = USER_CS, .rip = 0x401000, .rsp = 0x804000, .rflags = 0x202};
    struct hal_fault_info fault;
    for (unsigned int vector = 0; vector < 32; ++vector) {
        frame.vector = vector; frame.error = 21;
        x86_fault_decode(&frame, 0x12345000, &fault);
        assert(fault.code == vector && fault.detail == 21 && fault.flags == 0x202);
        assert(fault.from_user && fault.native_context == &frame && fault.name);
        assert(fault.critical == (vector == 2 || vector == 8 || vector == 18));
        assert(fault.address_valid == (vector == 14));
        assert(fault.address == (vector == 14 ? 0x12345000u:0));
        assert(fault.instruction_pointer == frame.rip && fault.stack_pointer == frame.rsp);
    }
    frame.vector = 14; frame.error = 21;
    x86_fault_decode(&frame, 0x1000, &fault);
    assert(fault.kind == HAL_FAULT_PAGE && fault.access == HAL_FAULT_EXECUTE && fault.protection_violation);
    frame.cs = KERNEL_CS; frame.error = 2;
    x86_fault_decode(&frame, 0, &fault);
    assert(!fault.from_user && fault.address_valid && fault.address == 0);
    assert(fault.access == HAL_FAULT_WRITE && !fault.protection_violation);
    frame.error = 0; x86_fault_decode(&frame, 0x2000, &fault);
    assert(fault.access == HAL_FAULT_READ);
    frame.vector = 2; frame.cs = USER_CS;
    x86_fault_decode(&frame, 0xdead, &fault);
    assert(fault.kind == HAL_FAULT_NMI && fault.from_user && fault.critical && !fault.address_valid);
    frame.vector = 8; x86_fault_decode(&frame, 0xdead, &fault);
    assert(fault.kind == HAL_FAULT_DOUBLE && fault.critical);
    frame.vector = 255; x86_fault_decode(&frame, 0xdead, &fault);
    assert(fault.kind == HAL_FAULT_OTHER && !strcmp(fault.name, "Interrupcao inesperada"));
    puts("OK: native faults to generic metadata; page access, user origin, NMI/DF/machine-check critical policy.");
}

static uint8_t ports[65536], master_isr, slave_isr;
static struct { uint16_t port; uint8_t value; } writes[128];
static unsigned int write_count;
void outb(uint16_t port, uint8_t value) {
    assert(write_count < 128); writes[write_count].port = port;
    writes[write_count++].value = value; ports[port] = value;
}
uint8_t inb(uint16_t port) {
    if (port == 0x20) return master_isr;
    if (port == 0xa0) return slave_isr;
    return ports[port];
}
void log_write(enum log_level level, const char *module, const char *format, ...) {
    (void)level; (void)module; (void)format;
}
static unsigned int eoi_count(void) {
    unsigned int n = 0;
    for (unsigned int i = 0; i < write_count; ++i)
        if ((writes[i].port == 0x20 || writes[i].port == 0xa0) && writes[i].value == 0x20) ++n;
    return n;
}
static void pic(void) {
    assert(!platform_irq_controller_init()); enabled = false;
    assert(platform_irq_controller_init() && hal_irq_count() == 16);
    assert(ports[0x21] == 0xff && ports[0xa1] == 0xff);
    for (unsigned int i = 0; i < write_count; ++i)
        assert(writes[i].port != 0x40 && writes[i].port != 0x43);
    assert(hal_irq_mask(10, false));
    assert(!(ports[0xa1] & 4) && !(ports[0x21] & 4));
    assert(hal_irq_mask(10, true) && (ports[0xa1] & 4));
    assert(!hal_irq_mask(16, true));
    write_count = 0; assert(!hal_irq_dispatch(7) && eoi_count() == 0);
    master_isr = 0x80;
    write_count = 0; assert(hal_irq_dispatch(7) && eoi_count() == 1);
    write_count = 0; assert(!hal_irq_dispatch(15) && eoi_count() == 1);
    assert(writes[write_count-1].port == 0x20);
    slave_isr = 0x80;
    write_count = 0; assert(hal_irq_dispatch(15) && eoi_count() == 2);
    assert(writes[write_count-2].port == 0xa0 && writes[write_count-1].port == 0x20);
    write_count = 0; assert(hal_irq_dispatch(1) && eoi_count() == 1);
    puts("OK: PIC masks/cascade, IRQ7/IRQ15 spurious acknowledgements and slave-before-master EOI.");
}
int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--pic")) pic();
    else { registry(); faults(); }
}
