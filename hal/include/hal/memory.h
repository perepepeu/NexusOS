#ifndef NEXUS_HAL_MEMORY_H
#define NEXUS_HAL_MEMORY_H
#include <stdbool.h>
#include <stddef.h>
#include <hal/types.h>
#include <hal/page.h>
#include <hal/fault.h>
enum hal_memory_result {
    HAL_MEMORY_OK, HAL_MEMORY_NOT_READY, HAL_MEMORY_BAD_ARGUMENT, HAL_MEMORY_BAD_ADDRESS,
    HAL_MEMORY_BAD_PHYSICAL, HAL_MEMORY_BAD_FLAGS, HAL_MEMORY_PROTECTED, HAL_MEMORY_ALREADY_MAPPED,
    HAL_MEMORY_NOT_MAPPED, HAL_MEMORY_NO_MEMORY, HAL_MEMORY_UNSUPPORTED, HAL_MEMORY_ALREADY_INITIALIZED
};
enum hal_memory_permission {
    HAL_MEMORY_READ = 1, HAL_MEMORY_WRITE = 2, HAL_MEMORY_EXECUTE = 4, HAL_MEMORY_USER = 8
};
struct hal_memory_mapping { hal_phys_addr_t physical; uint64_t page_size; unsigned int permissions; };
struct hal_memory_geometry {
    uint64_t page_size, page_alignment, user_address_end;
    unsigned int physical_address_bits;
    bool execute_disable, supervisor_write_protect;
};
typedef uint64_t hal_space_id_t; /* Opaque backend token, never a dereferenceable pointer. */
/* Zero-initialize before create. No allocations for the handle itself. Only
 * the selected backend interprets this aligned storage; never copy live handles. */
struct address_space { _Alignas(16) unsigned char backend[128]; };
struct hal_memory_space_stats { size_t pages, tables; bool ready; };
const struct hal_memory_geometry *hal_memory_geometry(void);
bool hal_memory_permissions_valid(unsigned int permissions, bool user_space);
enum hal_memory_result hal_memory_map(hal_virt_addr_t address, hal_phys_addr_t physical, unsigned int permissions);
enum hal_memory_result hal_memory_alloc(hal_virt_addr_t address, unsigned int permissions, hal_phys_addr_t *physical);
/* Unmap transfers the data frame to the caller, including allocated mappings.
 * It releases empty private tables only. Caller must release returned data. */
enum hal_memory_result hal_memory_unmap(hal_virt_addr_t address, hal_phys_addr_t *physical);
enum hal_memory_result hal_memory_protect(hal_virt_addr_t address, unsigned int permissions);
bool hal_memory_query(hal_virt_addr_t address, struct hal_memory_mapping *mapping);
void hal_memory_invalidate(hal_virt_addr_t address);
void hal_memory_flush(void);
bool hal_memory_space_create(struct address_space *space);
bool hal_memory_space_destroy(struct address_space *space); /* Reject active. */
bool hal_memory_space_ready(const struct address_space *space);
bool hal_memory_space_stats(const struct address_space *space, struct hal_memory_space_stats *out);
hal_space_id_t hal_memory_space_id(const struct address_space *space);
hal_phys_addr_t hal_memory_space_alloc(struct address_space *space, hal_virt_addr_t address, unsigned int permissions);
bool hal_memory_space_map(struct address_space *space, hal_virt_addr_t address, hal_phys_addr_t physical, unsigned int permissions);
bool hal_memory_space_unmap(struct address_space *space, hal_virt_addr_t address, hal_phys_addr_t *physical);
bool hal_memory_space_protect(struct address_space *space, hal_virt_addr_t address, unsigned int permissions);
bool hal_memory_space_query(struct address_space *space, hal_virt_addr_t address, struct hal_memory_mapping *out);
/* Trusted loader copy may populate read-only executable pages before activation. */
bool hal_memory_space_copy(struct address_space *space, hal_virt_addr_t address, void *buffer, size_t bytes, bool to_user);
bool hal_memory_user_check(struct address_space *space, hal_virt_addr_t address, size_t bytes, bool writable);
bool hal_memory_user_copy(struct address_space *space, hal_virt_addr_t address, void *buffer, size_t bytes, bool to_user);
bool hal_memory_space_activate(struct address_space *space); /* NULL selects kernel. */
typedef bool (*hal_user_page_fault_handler)(const struct hal_fault_info *fault, void *context);
/* No demand paging: user page faults may terminate their process; kernel or
 * critical faults stay on the fatal path. Address zero is a valid fault address. */
bool hal_memory_page_fault_dispatch(const struct hal_fault_info *fault, hal_user_page_fault_handler handler, void *context);
#endif
