#ifndef NEXUS_X86_SYSCALL_H
#define NEXUS_X86_SYSCALL_H
#include <arch/interrupt_frame.h>
#include <syscall_request.h>
void x86_syscall_decode(const struct interrupt_frame *, struct syscall_request *);
void x86_syscall_encode(struct interrupt_frame *, struct syscall_result);
#endif
