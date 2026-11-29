#include <arch/context.h>
bool hal_context_initialize(struct hal_execution_context *context, hal_virt_addr_t stack,
        size_t bytes, void (*entry)(void)) {
    if (!context || !entry || !stack || (stack & 15) || (bytes & 15) ||
            bytes < 64 || bytes > UINTPTR_MAX - stack) return false;
    /* Six callee-saved registers, RET and alignment padding. SysV entry RSP%16=8. */
    uintptr_t *saved = (uintptr_t *)(uintptr_t)(stack + bytes - 64);
    for (unsigned int i = 0; i < 8; ++i) saved[i] = 0;
    saved[6] = (uintptr_t)entry;
    *context = (struct hal_execution_context){0};
    x86_context(context)->rsp = (uintptr_t)saved;
    return true;
}
bool hal_context_user_initialize(struct hal_user_context *context, hal_virt_addr_t entry,
        hal_virt_addr_t stack, uint64_t argument) {
    if (!context || entry < HAL_PAGE_SIZE || entry >= HAL_USER_ADDRESS_END ||
            stack < HAL_PAGE_SIZE || stack >= HAL_USER_ADDRESS_END) return false;
    *context = (struct hal_user_context){entry, stack, argument}; return true;
}
hal_virt_addr_t hal_context_user_stack_pointer(hal_virt_addr_t top) {
    return top > HAL_PAGE_SIZE && top <= HAL_USER_ADDRESS_END && !(top & 15) ? top - 8 : 0;
}
bool x86_user_return_valid(const struct interrupt_frame *frame) {
    return frame && frame->cs == USER_CS && frame->ss == USER_DS &&
        frame->rip < HAL_USER_ADDRESS_END && frame->rsp < HAL_USER_ADDRESS_END &&
        !(frame->rflags & ((3ull << 12) | (1ull << 14) | (1ull << 17)));
}
