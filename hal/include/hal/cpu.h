#ifndef NEXUS_HAL_CPU_H
#define NEXUS_HAL_CPU_H
#include <stdbool.h>
#include <hal/types.h>
enum hal_architecture { HAL_ARCH_X86_64 = 1 };
enum hal_cpu_capability {
    HAL_CPU_MSR = 1u << 0, HAL_CPU_APIC = 1u << 1,
    HAL_CPU_X2APIC = 1u << 2, HAL_CPU_SYSENTER = 1u << 3,
    HAL_CPU_NX = 1u << 4, HAL_CPU_LONG_MODE = 1u << 5,
    HAL_CPU_TSC = 1u << 6, HAL_CPU_FPU = 1u << 7,
    HAL_CPU_SSE2 = 1u << 8, HAL_CPU_XSAVE = 1u << 9,
};
struct hal_cpu_info {
    enum hal_architecture architecture;
    const char *architecture_name;
    char vendor[13];
    uint32_t capabilities, family, model, stepping;
    unsigned int word_bits, physical_address_bits, virtual_address_bits;
    bool little_endian;
};
/* Query is nonprivileged. Init is BSP-only, after exception tables and before
 * user tasks; it applies the existing CPU policy once. No AP startup exists. */
void hal_cpu_query(struct hal_cpu_info *out);
bool hal_cpu_init(void);
const struct hal_cpu_info *hal_cpu_get_info(void); /* NULL before init. */
hal_cpu_id_t hal_cpu_current_id(void);
unsigned int hal_cpu_online_count(void);
void hal_cpu_relax(void);
/* wait requires IRQs enabled; enable_and_wait enables and waits atomically. */
void hal_wait_interrupt(void);
void hal_enable_and_wait(void);
/* Scheduler idle: enter with IRQs masked, enable/wait, return masked. */
void hal_idle_wait(void);
__attribute__((noreturn)) void hal_cpu_halt(void);
#endif
