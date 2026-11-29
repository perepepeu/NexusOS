#ifndef NEXUS_X86_INTERRUPT_FRAME_H
#define NEXUS_X86_INTERRUPT_FRAME_H
#include <stdint.h>
enum { KERNEL_CS = 0x08, KERNEL_DS = 0x10, USER_CS = 0x2b, USER_DS = 0x33 };

/* Ordem exata dos registros salvos por interrupt_common em Assembly. */
struct interrupt_frame {
    uint64_t r15, r14, r13, r12, r11, r10, r9, r8;
    uint64_t rbp, rdi, rsi, rdx, rcx, rbx, rax;
    uint64_t vector, error, rip, cs, rflags, rsp, ss;
};

#endif
