#include <hal/context.h>
#include <pmm.h>
#include <panic.h>
bool hal_context_user_stack_map(struct address_space *space, hal_virt_addr_t base,
        size_t pages, hal_virt_addr_t *initial_stack) {
    if (!space || !initial_stack || !pages || base < HAL_PAGE_SIZE ||
            (base & HAL_PAGE_MASK) || base >= HAL_USER_ADDRESS_END ||
            pages > (HAL_USER_ADDRESS_END - base) / HAL_PAGE_SIZE) return false;
    hal_virt_addr_t top = base + pages * HAL_PAGE_SIZE;
    hal_virt_addr_t stack = hal_context_user_stack_pointer(top);
    if (!stack) return false;
    size_t mapped = 0;
    while (mapped < pages && hal_memory_space_alloc(space, base + mapped * HAL_PAGE_SIZE,
            HAL_MEMORY_READ | HAL_MEMORY_WRITE | HAL_MEMORY_USER)) ++mapped;
    if (mapped != pages) {
        while (mapped) {
            hal_phys_addr_t physical;
            KASSERT(hal_memory_space_unmap(space, base + --mapped * HAL_PAGE_SIZE, &physical));
            KASSERT(pmm_free_page(physical) == PMM_OK);
        }
        return false;
    }
    *initial_stack = stack; return true;
}
