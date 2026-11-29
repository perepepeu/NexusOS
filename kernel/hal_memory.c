#include <hal/memory.h>
bool hal_memory_permissions_valid(unsigned int permissions, bool user_space) {
    const unsigned int all = HAL_MEMORY_READ | HAL_MEMORY_WRITE | HAL_MEMORY_EXECUTE | HAL_MEMORY_USER;
    return !(permissions & ~all) && (permissions & HAL_MEMORY_READ) &&
        !!(permissions & HAL_MEMORY_USER) == user_space &&
        (permissions & (HAL_MEMORY_WRITE | HAL_MEMORY_EXECUTE)) != (HAL_MEMORY_WRITE | HAL_MEMORY_EXECUTE);
}
bool hal_memory_page_fault_dispatch(const struct hal_fault_info *fault,
        hal_user_page_fault_handler handler, void *context) {
    return fault && handler && fault->kind == HAL_FAULT_PAGE && fault->address_valid &&
        fault->from_user && !fault->critical && handler(fault, context);
}
