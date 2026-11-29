#ifndef NEXUS_X86_INTERRUPTS_H
#define NEXUS_X86_INTERRUPTS_H
#include <arch/interrupt_frame.h>
#include <hal/fault.h>
void x86_tables_init(void);
void x86_tables_selftest(void);
void x86_set_kernel_stack(uint64_t top);
uint64_t x86_kernel_stack(void);
bool x86_fault_stack_valid(uint64_t vector, const struct interrupt_frame *frame);
__attribute__((noreturn)) void x86_test_double_fault(void);
void x86_apic_route_init(uint64_t hhdm, uint64_t physical, uint64_t virtual_base);
void x86_fault_decode(const struct interrupt_frame *frame, uint64_t fault_address,
    struct hal_fault_info *out);
#endif
