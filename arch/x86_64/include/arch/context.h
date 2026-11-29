#ifndef NEXUS_X86_CONTEXT_H
#define NEXUS_X86_CONTEXT_H
#include <hal/context.h>
#include <arch/interrupt_frame.h>
struct __attribute__((__may_alias__)) x86_execution_context { uintptr_t rsp; };
_Static_assert(sizeof(struct x86_execution_context) <= sizeof(struct hal_execution_context), "Context storage");
_Static_assert(_Alignof(struct x86_execution_context) <= _Alignof(struct hal_execution_context), "Context alignment");
static inline struct x86_execution_context *x86_context(struct hal_execution_context *c) { return c ? (void *)c->backend : NULL; }
static inline const struct x86_execution_context *x86_context_const(const struct hal_execution_context *c) { return c ? (const void *)c->backend : NULL; }
bool x86_user_return_valid(const struct interrupt_frame *);
bool x86_process_user_syscall(struct interrupt_frame *);
bool x86_process_user_fault(struct interrupt_frame *, uint64_t address);
void x86_process_user_return(struct interrupt_frame *);
#endif
