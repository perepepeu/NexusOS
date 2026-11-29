#include <arch/context.h>
#include <arch/interrupts.h>
#include <arch/syscall.h>
#include <process_runtime.h>
#include <hal/interrupts.h>
#include <interrupts.h>
#include <syscall.h>
#include <panic.h>
#include <log.h>
extern void x86_context_switch(uintptr_t *previous, uintptr_t next);
extern void x86_user_mode_enter(uint64_t entry, uint64_t stack, uint64_t argument) __attribute__((noreturn));
void hal_context_switch(struct hal_execution_context *previous, const struct hal_execution_context *next) {
    KASSERT(!hal_interrupts_enabled() && previous && next && previous != next);
    KASSERT(x86_context_const(next)->rsp);
    x86_context_switch(&x86_context(previous)->rsp, x86_context_const(next)->rsp);
}
void hal_context_set_kernel_stack(hal_virt_addr_t top) { interrupts_set_kernel_stack(top); }
hal_virt_addr_t hal_context_kernel_stack(void) { return interrupts_kernel_stack(); }
__attribute__((noreturn)) void hal_context_user_enter(const struct hal_user_context *context) {
    struct hal_user_context checked;
    KASSERT(context && !hal_interrupts_enabled());
    KASSERT(hal_context_user_initialize(&checked, context->entry, context->stack, context->argument));
    x86_user_mode_enter(checked.entry, checked.stack, checked.argument);
}
static void user_frame_check(struct interrupt_frame *frame, struct process_user_runtime *current) {
    KASSERT(process_current_user_runtime(current));
    uintptr_t start = (uintptr_t)frame;
    KASSERT(start >= current->stack_base && start - current->stack_base <= current->stack_bytes - sizeof *frame);
    KASSERT(hal_context_kernel_stack() == current->stack_base + current->stack_bytes);
}
bool x86_process_user_syscall(struct interrupt_frame *frame) {
    struct process_user_runtime current;
    if ((frame->cs & 3) != 3 || !process_current_user_runtime(&current)) return false;
    user_frame_check(frame, &current);
    x86_process_user_return(frame);
    /* INT80 is an interrupt gate. Enable only after validating this task's
     * frame; blocking syscalls retain their own stack across nested IRQs. */
    struct syscall_request request; x86_syscall_decode(frame, &request);
    hal_interrupt_enable();
    x86_syscall_encode(frame, syscall_dispatch(current.space, &request));
    hal_interrupt_disable(); return true;
}
void x86_process_user_return(struct interrupt_frame *frame) {
    if (!(frame->cs & 3)) return;
    if (!x86_user_return_valid(frame)) {
        frame->vector = 13; frame->error = 0;
        log_warn("user", "Retorno Ring 3 invalido: PID=%llu; processo sera encerrado.", (unsigned long long)process_current_pid());
        KASSERT(x86_process_user_fault(frame, 0));
    }
}
bool x86_process_user_fault(struct interrupt_frame *frame, uint64_t address) {
    if ((frame->cs & 3) != 3) return false;
    struct process_user_runtime current; user_frame_check(frame, &current);
    struct hal_fault_info fault; x86_fault_decode(frame, address, &fault);
    return process_user_fault(&fault);
}
