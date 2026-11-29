#ifndef NEXUS_X86_PAGING_H
#define NEXUS_X86_PAGING_H
#include <vmm.h>
#include <address_space.h>
#include <hal/memory_backend.h>
#define X86_PTE_PRESENT 1ull
#define X86_PTE_WRITE 2ull
#define X86_PTE_USER 4ull
#define X86_PTE_HUGE 128ull
#define X86_PTE_OWN_DATA (1ull << 9)
#define X86_PTE_OWN_TABLE (1ull << 10)
#define X86_PTE_NX (1ull << 63)
#define X86_PHYSICAL_MASK 0x000ffffffffff000ull
enum { X86_PT_ENTRIES = 512, X86_PAGING_LEVELS = 4 };
struct vmm_state {
    struct vmm_stats stats;
    struct hal_memory_ops ops;
    void *context;
    uint64_t physical_mask;
    unsigned int slot;
};
enum vmm_result vmm_core_init(struct vmm_state *, const struct hal_memory_ops *, void *, uint64_t, unsigned int);
enum vmm_result vmm_core_map(struct vmm_state *, uint64_t, uint64_t, unsigned int);
enum vmm_result vmm_core_alloc(struct vmm_state *, uint64_t, unsigned int, uint64_t *);
enum vmm_result vmm_core_unmap(struct vmm_state *, uint64_t, uint64_t *);
enum vmm_result vmm_core_protect(struct vmm_state *, uint64_t, unsigned int);
bool vmm_core_translate(struct vmm_state *, uint64_t, struct vmm_mapping *);
struct __attribute__((__may_alias__)) x86_address_space {
    struct hal_memory_ops ops;
    void *context;
    uint64_t root, physical_mask;
    size_t pages, tables;
    bool ready;
};
bool address_core_create(struct x86_address_space *, const struct hal_memory_ops *, void *, uint64_t kernel_root, uint64_t mask);
uint64_t address_core_alloc(struct x86_address_space *, uint64_t va, unsigned int flags);
bool address_core_translate(struct x86_address_space *, uint64_t va, struct vmm_mapping *out);
bool address_core_copy(struct x86_address_space *, uint64_t va, void *buffer, size_t bytes, bool to_user);
/* Interface de syscall: preflight integral, USER em todos os niveis e WRITE
 * obrigatorio para copyout. Comprimento zero ignora o ponteiro. */
bool address_core_user_check(struct x86_address_space *, uint64_t va, size_t bytes, bool writable);
bool address_core_user_copy(struct x86_address_space *, uint64_t va, void *buffer, size_t bytes, bool to_user);
bool address_core_destroy(struct x86_address_space *, uint64_t active_root);

_Static_assert(sizeof(struct x86_address_space) <= sizeof(struct address_space), "Address space storage too small");
_Static_assert(_Alignof(struct x86_address_space) <= _Alignof(struct address_space), "Address space alignment");
static inline struct x86_address_space *x86_space(struct address_space *s) {
    return s ? (void *)s->backend : NULL;
}
static inline const struct x86_address_space *x86_space_const(const struct address_space *s) {
    return s ? (const void *)s->backend : NULL;
}
static inline unsigned int x86_legacy_permissions(unsigned int permissions) {
    return ((permissions & HAL_MEMORY_WRITE) ? VMM_WRITE:0) |
        ((permissions & HAL_MEMORY_EXECUTE) ? VMM_EXEC:0);
}
static inline unsigned int x86_hal_permissions(unsigned int flags) {
    return HAL_MEMORY_READ | ((flags & VMM_WRITE) ? HAL_MEMORY_WRITE:0) |
        ((flags & VMM_EXEC) ? HAL_MEMORY_EXECUTE:0) | ((flags & VMM_USER) ? HAL_MEMORY_USER:0);
}
bool address_core_map(struct x86_address_space *, uint64_t, uint64_t, unsigned int, bool);
bool address_core_unmap(struct x86_address_space *, uint64_t, uint64_t *);
bool address_core_protect(struct x86_address_space *, uint64_t, unsigned int);
#endif
