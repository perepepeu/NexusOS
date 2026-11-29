#include <hal/memory.h>
#include <pmm.h>
#include <vmm.h>
#include <panic.h>
#include <log.h>
void hal_memory_selftest(void) {
    const struct hal_memory_geometry *geometry = hal_memory_geometry();
    KASSERT(geometry->page_size == HAL_PAGE_SIZE && geometry->page_alignment == HAL_PAGE_SIZE);
    KASSERT(geometry->execute_disable && geometry->supervisor_write_protect);
    struct pmm_stats before, after; struct vmm_stats initial, final;
    pmm_get_stats(&before); vmm_get_stats(&initial);
    uint64_t address = initial.window_base + (1ull << 29), physical = pmm_alloc_zeroed_page(), returned;
    KASSERT(physical && hal_memory_map(address,physical,HAL_MEMORY_READ | HAL_MEMORY_WRITE) == HAL_MEMORY_OK);
    *(volatile uint64_t *)(uintptr_t)address = 0x123456789abcdef0ull;
    KASSERT(hal_memory_map(address + HAL_PAGE_SIZE,physical,HAL_MEMORY_READ) == HAL_MEMORY_OK);
    KASSERT(*(volatile uint64_t *)(uintptr_t)(address + HAL_PAGE_SIZE) == 0x123456789abcdef0ull);
    KASSERT(hal_memory_protect(address,HAL_MEMORY_READ) == HAL_MEMORY_OK);
    struct hal_memory_mapping mapping;
    KASSERT(hal_memory_query(address,&mapping) && mapping.permissions == HAL_MEMORY_READ);
    KASSERT(hal_memory_unmap(address,&returned) == HAL_MEMORY_OK && returned == physical);
    KASSERT(hal_memory_unmap(address + HAL_PAGE_SIZE,&returned) == HAL_MEMORY_OK && returned == physical);
    KASSERT(pmm_free_page(physical) == PMM_OK);
    struct address_space space = {0};
    KASSERT(hal_memory_space_create(&space));
    KASSERT(hal_memory_space_alloc(&space,0x400000,HAL_MEMORY_READ | HAL_MEMORY_EXECUTE | HAL_MEMORY_USER));
    physical = pmm_alloc_zeroed_page(); KASSERT(physical);
    KASSERT(hal_memory_space_map(&space,0x600000,physical,HAL_MEMORY_READ | HAL_MEMORY_WRITE | HAL_MEMORY_USER));
    KASSERT(hal_memory_space_protect(&space,0x600000,HAL_MEMORY_READ | HAL_MEMORY_USER));
    KASSERT(!hal_memory_user_check(&space,0x600000,1,true));
    KASSERT(hal_memory_space_activate(&space) && !hal_memory_space_destroy(&space));
    KASSERT(hal_memory_space_activate(NULL) && hal_memory_space_destroy(&space));
    KASSERT(pmm_page_allocated(physical) && pmm_free_page(physical) == PMM_OK);
    pmm_get_stats(&after); vmm_get_stats(&final);
    KASSERT(before.allocated_pages == after.allocated_pages && before.free_pages == after.free_pages);
    KASSERT(initial.mapped_pages == final.mapped_pages && initial.table_pages == final.table_pages);
    log_info("test", "HAL memoria: permissoes, aliases, contexto ativo e liberacao integral: OK.");
}
