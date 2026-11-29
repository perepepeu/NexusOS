#include <arch/cpu.h>
#include <stddef.h>
static struct hal_cpu_info cpu;
static bool initialized;

bool hal_cpu_init(void) {
    if (initialized) return true;
    hal_cpu_query(&cpu);
    if (!(cpu.capabilities & HAL_CPU_MSR) || !(cpu.capabilities & HAL_CPU_LONG_MODE)) return false;
    /* Preserve the INT80-only user policy: no unconfigured syscall entry,
     * shared FPU/SIMD, TLS base, FSGSBASE or user performance counters. */
    x86_write_msr(0xc0000080u, x86_read_msr(0xc0000080u) & ~1ull);
    x86_write_msr(0xc0000100u, 0); x86_write_msr(0xc0000101u, 0); x86_write_msr(0xc0000102u, 0);
    if (cpu.capabilities & HAL_CPU_SYSENTER) x86_write_msr(0x174, 0);
    x86_write_cr0(x86_read_cr0() | (1u << 3));
    x86_write_cr4(x86_read_cr4() & ~((1ull << 16) | (1ull << 8)));
    initialized = true;
    return true;
}
const struct hal_cpu_info *hal_cpu_get_info(void) { return initialized ? &cpu : NULL; }
hal_cpu_id_t hal_cpu_current_id(void) { return HAL_BOOT_CPU_ID; }
unsigned int hal_cpu_online_count(void) { return 1; }
void hal_cpu_relax(void) { __asm__ volatile ("pause" : : : "memory"); }
void hal_wait_interrupt(void) { __asm__ volatile ("hlt" : : : "memory"); }
void hal_enable_and_wait(void) { __asm__ volatile ("sti; hlt" : : : "memory"); }
void hal_idle_wait(void) { __asm__ volatile ("sti; hlt; cli" : : : "memory"); }
__attribute__((noreturn)) void hal_cpu_halt(void) {
    for (;;) __asm__ volatile ("cli; hlt" : : : "memory");
}
