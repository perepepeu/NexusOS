#ifndef NEXUS_HAL_IRQ_CONTROLLER_H
#define NEXUS_HAL_IRQ_CONTROLLER_H
#include <hal/interrupts.h>
/* Backend contract. Install once at boot with CPU IRQs disabled. Context has
 * kernel lifetime. begin=false owns any special spurious acknowledgement;
 * end is called exactly once only after begin=true. */
struct hal_irq_controller {
    unsigned int line_count;
    bool (*begin)(void *context, unsigned int line);
    void (*end)(void *context, unsigned int line);
    bool (*mask)(void *context, unsigned int line, bool masked);
    void *context;
};
bool hal_irq_controller_install(const struct hal_irq_controller *controller);
#endif
