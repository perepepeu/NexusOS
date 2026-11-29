#ifndef NEXUS_HAL_CONTEXT_H
#define NEXUS_HAL_CONTEXT_H
#include <hal/memory.h>
/* Zero-initialize; only the CPU backend interprets this storage. Do not copy a
 * live context. Its kernel stack must remain mapped until switched away. */
struct hal_execution_context { _Alignas(16) unsigned char backend[16]; };
struct hal_user_context { hal_virt_addr_t entry, stack; uint64_t argument; };
bool hal_context_initialize(struct hal_execution_context *, hal_virt_addr_t stack,
    size_t bytes, void (*entry)(void));
/* Current CPU only, IRQs disabled, next prepared/suspended and distinct. */
void hal_context_switch(struct hal_execution_context *previous, const struct hal_execution_context *next);
void hal_context_set_kernel_stack(hal_virt_addr_t top);
hal_virt_addr_t hal_context_kernel_stack(void);
bool hal_context_user_initialize(struct hal_user_context *, hal_virt_addr_t entry,
    hal_virt_addr_t stack, uint64_t argument);
/* Architecture ABI's initial SP for a flat image, before the first entry. */
hal_virt_addr_t hal_context_user_stack_pointer(hal_virt_addr_t top);
/* Inactive space only; maps zeroed RW user pages transactionally. */
bool hal_context_user_stack_map(struct address_space *, hal_virt_addr_t base,
    size_t pages, hal_virt_addr_t *initial_stack);
__attribute__((noreturn)) void hal_context_user_enter(const struct hal_user_context *);
#endif
