#include <arch/syscall.h>
void x86_syscall_decode(const struct interrupt_frame *frame, struct syscall_request *out) {
    *out = (struct syscall_request){frame->rax, {frame->rdi, frame->rsi, frame->rdx}};
}
void x86_syscall_encode(struct interrupt_frame *frame, struct syscall_result result) {
    frame->rax = (uint64_t)result.value;
}
