#include <arch/cpu.h>
#include <arch/paging.h>
#include <pmm.h>
#include <io.h>
#include <log.h>
#include <panic.h>
#include <memory.h>

static struct vmm_state manager;
static uint64_t direct_map;
static struct hal_memory_geometry geometry = {HAL_PAGE_SIZE, HAL_PAGE_SIZE, HAL_USER_ADDRESS_END, 0, false, false};

static uint64_t allocate(void *context) { (void)context; return pmm_alloc_zeroed_page(); }
static void release(void *context, uint64_t physical) {
    (void)context;
    KASSERT(pmm_free_page(physical) == PMM_OK);
}
static void *table(void *context, uint64_t physical) {
    (void)context;
    return physical && physical <= UINT64_MAX - direct_map ? (uint64_t *)(uintptr_t)(direct_map + physical) : 0;
}
static bool allocated(void *context, uint64_t physical) { (void)context; return pmm_page_allocated(physical); }
static void invalidate(void *context, uint64_t va) {
    (void)context;
    hal_memory_invalidate(va);
}
static void flush(void *context) {
    (void)context;
    hal_memory_flush();
}

enum vmm_result vmm_init(uint64_t hhdm) {
    if (manager.stats.ready) return VMM_ALREADY_INITIALIZED;
    const struct hal_cpu_info *cpu = hal_cpu_get_info();
    if (!cpu || !(cpu->capabilities & HAL_CPU_NX)) return VMM_UNSUPPORTED;
    unsigned int bits = cpu->physical_address_bits;
    uint64_t flags = irq_save(), cr3, cr4;
    cr3 = x86_read_cr3();
    cr4 = x86_read_cr4();
    if (cr4 & ((1u << 12) | (1u << 17))) { irq_restore(flags); return VMM_UNSUPPORTED; }
    direct_map = hhdm;
    struct hal_memory_ops ops = {allocate, release, table, allocated, invalidate, flush};
    enum vmm_result result = vmm_core_init(&manager, &ops, 0, cr3 & 0x000ffffffffff000ull, bits);
    if (result == VMM_OK) {
        x86_write_msr(0xc0000080u, x86_read_msr(0xc0000080u) | (1u << 11));
        x86_write_cr0(x86_read_cr0() | (1u << 16));
        uint64_t root = manager.stats.root_address | (cr3 & 0x18);
        x86_write_cr3(root);
        geometry.physical_address_bits = bits; geometry.execute_disable = true; geometry.supervisor_write_protect = true;
    }
    irq_restore(flags);
    return result;
}

enum vmm_result vmm_map_page(uint64_t va, uint64_t physical, unsigned int permissions) {
    uint64_t flags = irq_save();
    enum vmm_result result = vmm_core_map(&manager, va, physical, permissions);
    irq_restore(flags); return result;
}
enum vmm_result vmm_alloc_page(uint64_t va, unsigned int permissions, uint64_t *physical) {
    uint64_t flags = irq_save();
    enum vmm_result result = vmm_core_alloc(&manager, va, permissions, physical);
    irq_restore(flags); return result;
}
enum vmm_result vmm_unmap_page(uint64_t va, uint64_t *physical) {
    uint64_t flags = irq_save();
    enum vmm_result result = vmm_core_unmap(&manager, va, physical);
    irq_restore(flags); return result;
}
enum vmm_result vmm_protect_page(uint64_t va, unsigned int permissions) {
    uint64_t flags = irq_save();
    enum vmm_result result = vmm_core_protect(&manager, va, permissions);
    irq_restore(flags); return result;
}
bool vmm_translate(uint64_t va, struct vmm_mapping *mapping) {
    uint64_t flags = irq_save();
    bool present = vmm_core_translate(&manager, va, mapping);
    irq_restore(flags); return present;
}
void vmm_get_stats(struct vmm_stats *stats) {
    if (!stats) return;
    uint64_t flags = irq_save(); *stats = manager.stats; irq_restore(flags);
}
extern void hal_memory_selftest(void);
void vmm_selftest(uint64_t hhdm, unsigned int fault) {
    if (!fault) hal_memory_selftest();
    struct pmm_stats before, after;
    struct vmm_stats initial, final;
    pmm_get_stats(&before); vmm_get_stats(&initial);
    uint64_t base = initial.window_base, a, b, alias;
    struct vmm_mapping mapping;
    KASSERT(vmm_translate((uintptr_t)vmm_selftest, &mapping) && (mapping.flags & VMM_EXEC));
    KASSERT(vmm_alloc_page(base + 0x2000, VMM_WRITE, &a) == VMM_OK);
    KASSERT(vmm_alloc_page(base + 0x3000, VMM_WRITE, &b) == VMM_OK && a != b);
    volatile uint64_t *first = (volatile uint64_t *)(uintptr_t)(base + 0x2000);
    volatile uint64_t *second = (volatile uint64_t *)(uintptr_t)(base + 0x3000);
    KASSERT(*first == 0 && *second == 0);
    *first = 0x1122334455667788ull; *second = 0x8877665544332211ull;
    KASSERT(*first != *second);
    KASSERT(vmm_translate(base + 0x207b, &mapping) && mapping.physical == a + 123 &&
        mapping.page_size == 4096 && mapping.flags == VMM_WRITE);
    KASSERT(vmm_translate(hhdm + a, &mapping) && mapping.physical == a);
    KASSERT(vmm_map_page(base + 0x4000, a, VMM_WRITE) == VMM_OK);
    volatile uint64_t *third = (volatile uint64_t *)(uintptr_t)(base + 0x4000);
    *third = 7; KASSERT(*first == 7 && *second == 0x8877665544332211ull);
    KASSERT(vmm_map_page(base + 0x4000, b, 0) == VMM_ALREADY_MAPPED);
    KASSERT(vmm_protect_page(base + 0x4000, 0) == VMM_OK);
    KASSERT(vmm_translate(base + 0x4000, &mapping) && mapping.flags == 0);
    *first = 9; KASSERT(*third == 9);
    KASSERT(vmm_unmap_page(base + 0x4000, &alias) == VMM_OK && alias == a && pmm_page_allocated(a));
    KASSERT(vmm_unmap_page(base + 0x4000, 0) == VMM_NOT_MAPPED);
    KASSERT(vmm_map_page((uintptr_t)vmm_selftest & ~4095ull, a, 0) == VMM_PROTECTED);
    KASSERT(vmm_map_page(0x0000800000000000ull, a, 0) == VMM_BAD_ADDRESS);
    KASSERT(vmm_map_page(base + 1, a, 0) == VMM_BAD_ADDRESS);
    KASSERT(vmm_map_page(base, a, VMM_WRITE | VMM_EXEC) == VMM_BAD_FLAGS);
    KASSERT(vmm_unmap_page(base + 0x2000, 0) == VMM_OK && pmm_free_page(a) == PMM_OK);
    KASSERT(vmm_unmap_page(base + 0x3000, 0) == VMM_OK && pmm_free_page(b) == PMM_OK);
    KASSERT(vmm_alloc_page(base + 0x4000, VMM_WRITE, &a) == VMM_OK);
    *(volatile uint8_t *)(uintptr_t)(base + 0x4000) = 0xc3; /* RET */
    KASSERT(vmm_protect_page(base + 0x4000, VMM_EXEC) == VMM_OK);
    ((void (*)(void))(uintptr_t)(base + 0x4000))();
    KASSERT(vmm_unmap_page(base + 0x4000, 0) == VMM_OK && pmm_free_page(a) == PMM_OK);
    uint64_t low_pages = 0, high_pages = 0;
    for (unsigned int i = 0; i < memory_get_stats()->region_count; ++i) {
        struct memory_region region; if (!memory_region_at(i, &region)) continue;
        const struct memory_region *entry = &region;
        if (entry->category != MEMORY_USABLE) continue;
        uint64_t count = entry->length / 4096;
        if (entry->base >= 0x100000000ull) { if (count > high_pages) high_pages = count; }
        else if (count > low_pages) low_pages = count;
    }
    if (high_pages > low_pages) {
        uint64_t count = low_pages + 1;
        a = pmm_alloc_pages(count, 1);
        KASSERT(a >= 0x100000000ull);
        KASSERT(vmm_map_page(base + 0x6000, a, VMM_WRITE) == VMM_OK);
        *(volatile uint64_t *)(uintptr_t)(base + 0x6000) = 0x123456789abcdef0ull;
        KASSERT(*(volatile uint64_t *)(uintptr_t)(hhdm + a) == 0x123456789abcdef0ull);
        KASSERT(vmm_unmap_page(base + 0x6000, 0) == VMM_OK && pmm_free_pages(a, count) == PMM_OK);
        log_info("test", "VMM: frame acima de 4 GiB mapeado e acessado OK.");
    }
    pmm_get_stats(&after); vmm_get_stats(&final);
    KASSERT(before.free_pages == after.free_pages && before.allocated_pages == after.allocated_pages);
    KASSERT(final.mapped_pages == initial.mapped_pages && final.table_pages == initial.table_pages);
    log_info("test", "VMM: CR3, aliases, isolamento, permissoes e limpeza OK.");
    if (fault) {
        uint64_t va = base + 0x5000;
        KASSERT(vmm_alloc_page(va, VMM_WRITE, &a) == VMM_OK);
        if (fault == 1) {
            KASSERT(vmm_unmap_page(va, 0) == VMM_OK && pmm_free_page(a) == PMM_OK);
            (void)*(volatile uint64_t *)(uintptr_t)va;
        } else if (fault == 2) {
            KASSERT(vmm_protect_page(va, 0) == VMM_OK);
            *(volatile uint64_t *)(uintptr_t)va = 123;
        } else {
            *(volatile uint8_t *)(uintptr_t)va = 0xc3;
            KASSERT(vmm_protect_page(va, 0) == VMM_OK);
            ((void (*)(void))(uintptr_t)va)();
        }
        PANIC(ERR_SELFTEST, "Protecao virtual nao gerou page fault.");
    }
}

const struct hal_memory_geometry *hal_memory_geometry(void) { return &geometry; }
bool hal_memory_context_get(struct hal_memory_context *out) {
    if (!out) return false;
    hal_interrupt_state_t state = hal_interrupt_save(); bool ok = manager.stats.ready;
    if (ok) *out = (struct hal_memory_context){manager.ops, manager.context, manager.stats.root_address, geometry.physical_address_bits};
    hal_interrupt_restore(state); return ok;
}
void hal_memory_invalidate(hal_virt_addr_t address) {
    hal_interrupt_state_t state = hal_interrupt_save(); x86_invalidate_page(address); hal_interrupt_restore(state);
}
void hal_memory_flush(void) {
    hal_interrupt_state_t state = hal_interrupt_save(); x86_write_cr3(x86_read_cr3()); hal_interrupt_restore(state);
}
enum hal_memory_result hal_memory_map(hal_virt_addr_t va, hal_phys_addr_t pa, unsigned int permissions) {
    if (!hal_memory_permissions_valid(permissions, false)) return HAL_MEMORY_BAD_FLAGS;
    return (enum hal_memory_result)vmm_map_page(va, pa, x86_legacy_permissions(permissions));
}
enum hal_memory_result hal_memory_alloc(hal_virt_addr_t va, unsigned int permissions, hal_phys_addr_t *pa) {
    if (!hal_memory_permissions_valid(permissions, false)) { if (pa) *pa = 0; return HAL_MEMORY_BAD_FLAGS; }
    return (enum hal_memory_result)vmm_alloc_page(va, x86_legacy_permissions(permissions), pa);
}
enum hal_memory_result hal_memory_unmap(hal_virt_addr_t va, hal_phys_addr_t *pa) {
    if (!pa) return HAL_MEMORY_BAD_ARGUMENT;
    return (enum hal_memory_result)vmm_unmap_page(va, pa);
}
enum hal_memory_result hal_memory_protect(hal_virt_addr_t va, unsigned int permissions) {
    if (!hal_memory_permissions_valid(permissions, false)) return HAL_MEMORY_BAD_FLAGS;
    return (enum hal_memory_result)vmm_protect_page(va, x86_legacy_permissions(permissions));
}
bool hal_memory_query(hal_virt_addr_t va, struct hal_memory_mapping *out) {
    struct vmm_mapping native;
    if (!out || !vmm_translate(va, &native)) return false;
    *out = (struct hal_memory_mapping){native.physical, native.page_size, x86_hal_permissions(native.flags)}; return true;
}
