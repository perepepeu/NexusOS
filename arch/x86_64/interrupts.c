#include <timer.h>
#include <arch/cpu.h>
#include <arch/interrupts.h>
#include <arch/context.h>
#include <platform/interrupt_controller.h>
#include <platform/timer.h>
#include <hal/timer.h>
#include <hal/memory.h>
#include <interrupts.h>
#include <io.h>
#include <log.h>
#include <panic.h>
#include <process.h>
#include <user_mode.h>
#include <stddef.h>

static volatile uint64_t breakpoints;
extern unsigned int interrupt_register_test(void);
extern void hal_cpu_selftest(void);
extern void hal_time_selftest(void);
static void scheduler_tick(uint64_t now, void *context) {
    (void)context; process_on_tick(now);
}
static bool user_page_fault(const struct hal_fault_info *fault, void *context) {
    return x86_process_user_fault(context, fault->address);
}
void interrupt_dispatch(struct interrupt_frame *frame) {
    if (frame->vector == 255) return; /* Spurious LAPIC: no EOI. */
    if (frame->vector == 0x80 && x86_process_user_syscall(frame)) return;
    if (frame->vector >= 32 && frame->vector < 48) {
        unsigned int line = frame->vector - 32;
        bool accepted = hal_irq_dispatch(line);
        if (accepted && hal_timer_is_irq(line)) process_preempt(); /* EOI completed first. */
        return;
    }
    struct hal_fault_info fault;
    x86_fault_decode(frame, x86_read_cr2(), &fault);
    if (fault.kind == HAL_FAULT_PAGE) {
        if (hal_memory_page_fault_dispatch(&fault, user_page_fault, frame)) return;
    } else if (frame->vector < 32 && !fault.critical && x86_process_user_fault(frame, fault.address)) return;
    if (frame->vector == 3) {
        ++breakpoints;
        log_info("idt", "Breakpoint INT3 tratado; retornando por IRETQ.");
        return;
    }
    KASSERT(x86_fault_stack_valid(frame->vector, frame));
    kernel_exception(&fault);
}
void interrupts_init(uint64_t hhdm, uint64_t physical, uint64_t virtual) {
    hal_interrupt_disable();
    x86_tables_init();
    KASSERT(hal_cpu_init());
    x86_apic_route_init(hhdm, physical, virtual);
    KASSERT(platform_irq_controller_init());
    KASSERT(hal_timer_start(platform_timer_source(), HAL_TIME_HZ, scheduler_tick, NULL));
    struct hal_timer_info timer; KASSERT(hal_timer_info(&timer));
    log_info("irq", "PIC remapeado: 32-47. %s: %u Hz, IRQ0 habilitada.", timer.source, timer.physical_hz);
    hal_interrupt_enable();
    log_info("irq", "Interrupcoes habilitadas.");
}
void interrupts_set_kernel_stack(uint64_t top) { x86_set_kernel_stack(top); }
uint64_t interrupts_kernel_stack(void) { return x86_kernel_stack(); }
void interrupts_enable_irq(unsigned int line) { KASSERT(hal_irq_mask(line, false)); }
void interrupts_disable_irq(unsigned int line) { KASSERT(hal_irq_mask(line, true)); }
__attribute__((noreturn)) void interrupts_idle(void) { for (;;) hal_enable_and_wait(); }
__attribute__((noreturn)) void interrupts_test_double_fault(void) { x86_test_double_fault(); }

static unsigned int probe_calls;
static void irq_probe(unsigned int line, void *context) {
    KASSERT(line == 4 && context == &probe_calls && !hal_interrupts_enabled());
    ++probe_calls;
    KASSERT(!hal_irq_unregister(line, irq_probe, context));
}
void interrupts_selftest(void) {
    hal_cpu_selftest();
    hal_time_selftest();
    x86_tables_selftest();
    bool enabled = hal_interrupts_enabled();
    hal_interrupt_state_t outer = hal_interrupt_save(), inner = hal_interrupt_save();
    hal_interrupt_enable(); hal_interrupt_restore(inner);
    KASSERT(!hal_interrupts_enabled());
    hal_interrupt_restore(outer); KASSERT(hal_interrupts_enabled() == enabled);
    unsigned int before_calls = probe_calls;
    KASSERT(hal_irq_count() == 16 && hal_irq_register(4, irq_probe, &probe_calls));
    KASSERT(!hal_irq_register(4, irq_probe, &probe_calls));
    __asm__ volatile ("int $0x24" : : : "memory");
    KASSERT(probe_calls == before_calls + 1);
    KASSERT(!hal_irq_unregister(4, irq_probe, NULL));
    KASSERT(hal_irq_unregister(4, irq_probe, &probe_calls));
    __asm__ volatile ("int $0x24" : : : "memory");
    KASSERT(probe_calls == before_calls + 1 && hal_interrupts_enabled() == enabled);
    log_info("test", "HAL IRQ: registro, remocao, despacho e restauracao de estado: OK.");
    uint64_t saved_flags = irq_save(); uint8_t master_mask = inb(0x21), slave_mask = inb(0xa1);
    interrupts_disable_irq(1); KASSERT(inb(0x21) & 2);
    interrupts_enable_irq(1); KASSERT(!(inb(0x21) & 2));
    interrupts_enable_irq(10); KASSERT(!(inb(0xa1) & 4) && !(inb(0x21) & 4));
    interrupts_disable_irq(10); KASSERT(inb(0xa1) & 4);
    outb(0x21,master_mask); outb(0xa1,slave_mask); irq_restore(saved_flags);
    __asm__ volatile ("int $0x27; int $0x2f; int $0xff" : : : "memory");
    log_info("test","PIC: mascaras individuais/cascata e IRQs espurias OK.");
    uint64_t before = breakpoints;
    KASSERT(interrupt_register_test());
    KASSERT(breakpoints == before + 1);
    timer_wait(5);
    log_info("test", "GDT IDT INT3 registros e PIT: OK. ticks=%u", (unsigned int)hal_time_ticks());
}
