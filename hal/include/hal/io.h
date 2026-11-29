#ifndef NEXUS_HAL_IO_H
#define NEXUS_HAL_IO_H
#include <stdbool.h>
#include <stdint.h>
/* Existing single-CPU contract: save masks IRQs; restore re-enables only
 * when IF was set in the saved state. This is not an SMP lock. */
uint64_t irq_save(void);
void irq_restore(uint64_t state);
bool hal_interrupts_enabled(void);
void outb(uint16_t port, uint8_t value);
void outw(uint16_t port, uint16_t value);
void outl(uint16_t port, uint32_t value);
uint8_t inb(uint16_t port);
uint16_t inw(uint16_t port);
uint32_t inl(uint16_t port);
void hal_cpu_relax(void);
/* wait requires IRQs enabled; enable_and_wait atomically enables and waits. */
void hal_wait_interrupt(void);
void hal_enable_and_wait(void);
#endif
