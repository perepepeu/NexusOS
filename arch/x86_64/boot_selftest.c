#include <hal/selftest.h>
#include <boot/context.h>
#include <panic.h>
void hal_boot_fault_tests(void) {
    if (boot_option("selftest=divide")) {
        __asm__ volatile ("xor %%edx, %%edx; mov $1, %%eax; xor %%ecx, %%ecx; div %%ecx"
            : : : "rax", "rcx", "rdx", "cc");
        PANIC(ERR_SELFTEST, "Divisao por zero nao gerou excecao.");
    }
    if (boot_option("selftest=opcode")) __asm__ volatile ("ud2");
    if (boot_option("selftest=pagefault")) {
        (void)*(volatile uint64_t *)(uintptr_t)0x400000000000;
        PANIC(ERR_SELFTEST, "Endereco de teste deveria estar ausente.");
    }
    if (boot_option("selftest=protection")) {
        __asm__ volatile ("mov $0xfff8, %%ax; mov %%ax, %%ds" : : : "rax");
        PANIC(ERR_SELFTEST, "Seletor invalido nao gerou excecao.");
    }

}
