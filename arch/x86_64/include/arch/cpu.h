#ifndef NEXUS_X86_CPU_H
#define NEXUS_X86_CPU_H
#include <hal/cpu.h>
struct x86_cpuid_result { uint32_t a, b, c, d; };
typedef struct x86_cpuid_result (*x86_cpuid_query)(uint32_t leaf, uint32_t subleaf);
static inline struct x86_cpuid_result x86_cpuid(uint32_t leaf, uint32_t subleaf) {
    struct x86_cpuid_result r;
    __asm__ volatile ("cpuid" : "=a"(r.a), "=b"(r.b), "=c"(r.c), "=d"(r.d) : "a"(leaf), "c"(subleaf));
    return r;
}
void x86_cpu_describe(struct hal_cpu_info *out, x86_cpuid_query query);
#define X86_CONTROL_REGISTER(number) \
    static inline uint64_t x86_read_cr##number(void) { \
        uint64_t value; __asm__ volatile ("mov %%cr" #number ", %0" : "=r"(value) : : "memory"); return value; \
    } \
    static inline void x86_write_cr##number(uint64_t value) { \
        __asm__ volatile ("mov %0, %%cr" #number : : "r"(value) : "memory"); \
    }
X86_CONTROL_REGISTER(0)
X86_CONTROL_REGISTER(3)
X86_CONTROL_REGISTER(4)
#undef X86_CONTROL_REGISTER
static inline uint64_t x86_read_cr2(void) {
    uint64_t value; __asm__ volatile ("mov %%cr2, %0" : "=r"(value)); return value;
}
static inline uint64_t x86_read_msr(uint32_t index) {
    uint32_t low, high;
    __asm__ volatile ("rdmsr" : "=a"(low), "=d"(high) : "c"(index) : "memory");
    return ((uint64_t)high << 32) | low;
}
static inline void x86_write_msr(uint32_t index, uint64_t value) {
    __asm__ volatile ("wrmsr" : : "a"((uint32_t)value), "d"((uint32_t)(value >> 32)), "c"(index) : "memory");
}
static inline void x86_invalidate_page(hal_virt_addr_t address) {
    __asm__ volatile ("invlpg (%0)" : : "r"(address) : "memory");
}
#endif
