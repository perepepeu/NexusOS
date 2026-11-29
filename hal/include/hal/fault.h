#ifndef NEXUS_HAL_FAULT_H
#define NEXUS_HAL_FAULT_H
#include <stdbool.h>
#include <hal/types.h>
enum hal_fault_kind {
    HAL_FAULT_OTHER, HAL_FAULT_DIVIDE, HAL_FAULT_DEBUG, HAL_FAULT_INVALID_OPCODE,
    HAL_FAULT_PROTECTION, HAL_FAULT_PAGE, HAL_FAULT_NMI, HAL_FAULT_DOUBLE,
    HAL_FAULT_MACHINE_CHECK
};
enum hal_fault_access { HAL_FAULT_READ, HAL_FAULT_WRITE, HAL_FAULT_EXECUTE };
struct hal_fault_info {
    enum hal_fault_kind kind;
    const char *name;
    uint64_t code, detail, flags;
    hal_virt_addr_t instruction_pointer, stack_pointer, address;
    enum hal_fault_access access;
    bool from_user, critical, address_valid, protection_violation;
    /* Borrowed until exception return; only the matching CPU backend may
     * interpret this opaque native register context. Never persist it. */
    const void *native_context;
};
#endif
