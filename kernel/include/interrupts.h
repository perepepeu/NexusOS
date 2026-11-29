#ifndef NEXUS_INTERRUPTS_H
#define NEXUS_INTERRUPTS_H
#include <stdint.h>
#include <hal/interrupts.h>
struct interrupt_frame;

void interrupts_init(uint64_t hhdm, uint64_t kernel_physical, uint64_t kernel_virtual);
uint64_t timer_ticks(void);
void interrupts_set_kernel_stack(uint64_t top);
uint64_t interrupts_kernel_stack(void);
void timer_wait(unsigned int ticks);
__attribute__((noreturn)) void interrupts_idle(void);
void interrupt_dispatch(struct interrupt_frame *frame);
void interrupts_selftest(void);
void interrupts_enable_irq(unsigned int irq);
void interrupts_disable_irq(unsigned int irq);
__attribute__((noreturn)) void interrupts_test_double_fault(void);
#endif
