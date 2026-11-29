#include <hal/interrupts.h>
static bool enabled = true;
hal_interrupt_state_t hal_interrupt_save(void) { bool previous = enabled; enabled = false; return previous ? 512:0; }
void hal_interrupt_restore(hal_interrupt_state_t state) { enabled = (state & 512) != 0; }
bool hal_interrupts_enabled(void) { return enabled; }
void hal_interrupt_enable(void) { enabled = true; }
void hal_interrupt_disable(void) { enabled = false; }
