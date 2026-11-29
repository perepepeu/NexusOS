#ifndef NEXUS_HAL_MEMORY_BACKEND_H
#define NEXUS_HAL_MEMORY_BACKEND_H
#include <hal/memory.h>
/* Trusted physical backing provider, also injectable in host tests. Allocation
 * supplies zeroed frames; access returns mapped bytes, not page-table entries. */
struct hal_memory_ops {
    hal_phys_addr_t (*allocate)(void *);
    void (*release)(void *, hal_phys_addr_t);
    void *(*access)(void *, hal_phys_addr_t);
    bool (*allocated)(void *, hal_phys_addr_t);
    void (*invalidate)(void *, hal_virt_addr_t);
    void (*flush)(void *);
};
struct hal_memory_context {
    struct hal_memory_ops ops;
    void *context;
    hal_space_id_t kernel_space;
    unsigned int physical_address_bits;
};
bool hal_memory_context_get(struct hal_memory_context *out);
bool hal_memory_space_create_with(struct address_space *space, const struct hal_memory_context *context);
/* Host/loader path; caller guarantees the supplied active token is correct. */
bool hal_memory_space_destroy_with(struct address_space *space, hal_space_id_t active);
#endif
