#ifndef NEXUS_HAL_IO_H
#define NEXUS_HAL_IO_H
#include <stdbool.h>
#include <stdint.h>
#include <hal/interrupts.h>
#include <hal/cpu.h>
/* Compatibility aliases for hal_interrupt_save/restore. Restore the saved
 * enable state exactly. This is not an SMP lock. */
uint64_t irq_save(void);
void irq_restore(uint64_t state);
void outb(uint16_t port, uint8_t value);
void outw(uint16_t port, uint16_t value);
void outl(uint16_t port, uint32_t value);
uint8_t inb(uint16_t port);
uint16_t inw(uint16_t port);
uint32_t inl(uint16_t port);
#endif
