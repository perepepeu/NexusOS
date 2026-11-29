#ifndef NEXUS_PROCESS_RUNTIME_H
#define NEXUS_PROCESS_RUNTIME_H
#include <process_internal.h>
#include <hal/fault.h>
enum { PROCESS_STACK_PAGES = 4, PROCESS_STACK_STRIDE = 6 * HAL_PAGE_SIZE };
struct process_user_runtime { struct address_space *space; hal_virt_addr_t stack_base; size_t stack_bytes; };
bool process_current_user_runtime(struct process_user_runtime *out);
bool process_user_fault(const struct hal_fault_info *fault);
/* Internal selftest inspection. Caller must exclude scheduling while inspecting. */
struct process_fault_record { uint64_t pid, vector, error, cr2; };
struct process_manager *process_debug_manager(void);
int *process_debug_stack_budget(void);
hal_virt_addr_t process_debug_stack_window(void);
const struct process_fault_record *process_debug_last_fault(void);
#endif
