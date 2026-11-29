#include <arch/cpu.h>
#include <stddef.h>

void x86_cpu_describe(struct hal_cpu_info *out, x86_cpuid_query query) {
    if (!out || !query) return;
    *out = (struct hal_cpu_info){.architecture = HAL_ARCH_X86_64,
        .architecture_name = "x86_64", .word_bits = 64, .little_endian = true,
        .physical_address_bits = 36, .virtual_address_bits = 48};
    struct x86_cpuid_result basic = query(0, 0);
    uint32_t vendor[3] = {basic.b, basic.d, basic.c};
    for (unsigned int i = 0; i < 12; ++i) out->vendor[i] = (char)(vendor[i / 4] >> ((i % 4) * 8));
    if (basic.a >= 1) {
        struct x86_cpuid_result r = query(1, 0);
        unsigned int family = (r.a >> 8) & 15, model = (r.a >> 4) & 15;
        out->family = family + (family == 15 ? (r.a >> 20) & 255 : 0);
        out->model = model + ((family == 6 || family == 15) ? ((r.a >> 16) & 15) << 4 : 0);
        out->stepping = r.a & 15;
        if (r.d & (1u << 5)) out->capabilities |= HAL_CPU_MSR;
        if (r.d & (1u << 9)) out->capabilities |= HAL_CPU_APIC;
        if (r.d & (1u << 11)) out->capabilities |= HAL_CPU_SYSENTER;
        if (r.d & (1u << 4)) out->capabilities |= HAL_CPU_TSC;
        if (r.d & 1) out->capabilities |= HAL_CPU_FPU;
        if (r.d & (1u << 26)) out->capabilities |= HAL_CPU_SSE2;
        if (r.c & (1u << 21)) out->capabilities |= HAL_CPU_X2APIC;
        if (r.c & (1u << 26)) out->capabilities |= HAL_CPU_XSAVE;
    }
    struct x86_cpuid_result extended = query(0x80000000u, 0);
    if (extended.a >= 0x80000001u) {
        struct x86_cpuid_result r = query(0x80000001u, 0);
        if (r.d & (1u << 20)) out->capabilities |= HAL_CPU_NX;
        if (r.d & (1u << 29)) out->capabilities |= HAL_CPU_LONG_MODE;
    }
    if (extended.a >= 0x80000008u) {
        struct x86_cpuid_result r = query(0x80000008u, 0);
        unsigned int physical = r.a & 255, virtual = (r.a >> 8) & 255;
        if (physical >= 32 && physical <= 52) out->physical_address_bits = physical;
        if (virtual >= 32 && virtual <= 64) out->virtual_address_bits = virtual;
    }
}
void hal_cpu_query(struct hal_cpu_info *out) { x86_cpu_describe(out, x86_cpuid); }
