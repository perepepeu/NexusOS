#ifndef NEXUS_HAL_INTERRUPTS_H
#define NEXUS_HAL_INTERRUPTS_H
#include <stdbool.h>
#include <stdint.h>
/* Opaque saved CPU interrupt state. Only pass values obtained from save. */
typedef uint64_t hal_interrupt_state_t;
void hal_interrupt_enable(void);
void hal_interrupt_disable(void);
bool hal_interrupts_enabled(void);
hal_interrupt_state_t hal_interrupt_save(void);
/* Restore the saved enable state exactly; no other CPU flags are restored. */
void hal_interrupt_restore(hal_interrupt_state_t state);

enum { HAL_IRQ_CAPACITY = 256 };
typedef void (*hal_irq_handler)(unsigned int line, void *context);
unsigned int hal_irq_count(void);
/* One owner per logical controller line. Register does not unmask. Remove
 * matches handler+context and masks before detaching. Neither may run inside
 * a dispatched callback or NMI. Context must remain live until removal. */
bool hal_irq_register(unsigned int line, hal_irq_handler handler, void *context);
bool hal_irq_unregister(unsigned int line, hal_irq_handler handler, void *context);
bool hal_irq_mask(unsigned int line, bool masked);
/* CPU backend only: IF must be clear. No sleeping, yielding or enabling IRQs
 * in callbacks. Recognizes spurious requests; completes EOI before returning.
 * True means a real request was acknowledged, even if it had no handler. */
bool hal_irq_dispatch(unsigned int line);
#endif
