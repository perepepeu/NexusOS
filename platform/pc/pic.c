#include <platform/interrupt_controller.h>
#include <hal/irq_controller.h>
#include <io.h>
#include <log.h>
#include <process.h>
static void pic_write(uint16_t port, uint8_t value) {
    outb(port, value);
    outb(0x80, 0); /* Espera de I/O durante a inicializacao do PIC. */
}


static bool pic_begin(void *context, unsigned int line) {
    (void)context;
    if (line == 7) { outb(0x20, 0x0b); return (inb(0x20) & 0x80) != 0; }
    if (line == 15) {
        outb(0xa0, 0x0b);
        if (!(inb(0xa0) & 0x80)) { outb(0x20, 0x20); return false; }
    }
    return true;
}
static void pic_end(void *context, unsigned int line) {
    (void)context;
    if (line >= 8) outb(0xa0, 0x20);
    outb(0x20, 0x20);
}
static bool pic_mask(void *context, unsigned int line, bool masked) {
    (void)context;
    if (line >= 16) return false;
    uint16_t port = line < 8 ? 0x21 : 0xa1;
    uint8_t value = inb(port), bit = 1u << (line % 8);
    outb(port, masked ? value | bit : value & ~bit);
    if (!masked && line >= 8) outb(0x21, inb(0x21) & ~(1u << 2));
    return true;
}
static const struct hal_irq_controller pic_controller = {16, pic_begin, pic_end, pic_mask, 0};
bool platform_irq_controller_init(void) {
    if (hal_interrupts_enabled()) return false;
    pic_write(0x21, 0xff); pic_write(0xa1, 0xff);
    pic_write(0x20, 0x11); pic_write(0xa0, 0x11);
    pic_write(0x21, 0x20); pic_write(0xa1, 0x28);
    pic_write(0x21, 0x04); pic_write(0xa1, 0x02);
    pic_write(0x21, 0x01); pic_write(0xa1, 0x01);
    pic_write(0x21, 0xfe); pic_write(0xa1, 0xff); /* Apenas IRQ0 habilitada. */
    unsigned int divisor = 1193182 / SCHEDULER_PIT_HZ;
    outb(0x43, 0x36);
    outb(0x40, divisor & 255);
    outb(0x40, divisor >> 8);
    log_info("irq", "PIC remapeado: 32-47. PIT: 100 Hz, IRQ0 habilitada.");
    return hal_irq_controller_install(&pic_controller);
}
