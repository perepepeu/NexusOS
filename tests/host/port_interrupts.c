#include <hal/io.h>
uint64_t irq_save(void) { return hal_interrupt_save(); }
void irq_restore(uint64_t state) { hal_interrupt_restore(state); }
