#include <hal/interrupts.h>
#include <hal/io.h>

void hal_interrupt_enable(void) { __asm__ volatile ("sti" : : : "memory"); }
void hal_interrupt_disable(void) { __asm__ volatile ("cli" : : : "memory"); }
bool hal_interrupts_enabled(void) {
    uint64_t flags; __asm__ volatile ("pushfq; pop %0" : "=r"(flags));
    return (flags & (1u << 9)) != 0;
}
hal_interrupt_state_t hal_interrupt_save(void) {
    uint64_t flags;
    __asm__ volatile ("pushfq; pop %0; cli" : "=r"(flags) : : "memory");
    return flags;
}
void hal_interrupt_restore(hal_interrupt_state_t state) {
    if (state & (1u << 9)) hal_interrupt_enable();
    else hal_interrupt_disable();
}
/* Compatibility for existing callers. Saved tokens keep their old encoding. */
uint64_t irq_save(void) { return hal_interrupt_save(); }
void irq_restore(uint64_t state) { hal_interrupt_restore(state); }
