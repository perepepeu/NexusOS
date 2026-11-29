#include <arch/cpu.h>
#include <arch/paging.h>
#include <hal/interrupts.h>
#include <panic.h>
bool hal_memory_space_create(struct address_space *space) {
    hal_interrupt_state_t state = hal_interrupt_save(); struct hal_memory_context context;
    bool ok = hal_memory_context_get(&context) && hal_memory_space_create_with(space, &context);
    hal_interrupt_restore(state); return ok;
}
bool hal_memory_space_destroy(struct address_space *space) {
    hal_interrupt_state_t state = hal_interrupt_save();
    bool ok = hal_memory_space_destroy_with(space, x86_read_cr3() & X86_PHYSICAL_MASK);
    hal_interrupt_restore(state); return ok;
}
uint64_t address_space_kernel_root(void) {
    struct hal_memory_context context; KASSERT(hal_memory_context_get(&context)); return context.kernel_space;
}
bool hal_memory_space_activate(struct address_space *space) {
    hal_interrupt_state_t state = hal_interrupt_save();
    uint64_t root = space ? hal_memory_space_id(space) : address_space_kernel_root();
    bool ok = root && !(root & HAL_PAGE_MASK);
    if (ok && (x86_read_cr3() & X86_PHYSICAL_MASK) != root) x86_write_cr3(root);
    hal_interrupt_restore(state); return ok;
}
bool address_space_create(struct address_space *s) { return hal_memory_space_create(s); }
uint64_t address_space_alloc(struct address_space *s, uint64_t va, unsigned int flags) {
    if (flags & ~(VMM_WRITE | VMM_EXEC)) return 0;
    return hal_memory_space_alloc(s, va, x86_hal_permissions(flags | VMM_USER));
}
bool address_space_copy(struct address_space *s, uint64_t va, void *buffer, size_t bytes, bool to_user) {
    return hal_memory_space_copy(s, va, buffer, bytes, to_user);
}
bool address_space_destroy(struct address_space *s) { return hal_memory_space_destroy(s); }
bool address_user_check(struct address_space *s, uint64_t va, size_t bytes, bool write) {
    return hal_memory_user_check(s, va, bytes, write);
}
bool address_user_copy(struct address_space *s, uint64_t va, void *buffer, size_t bytes, bool to_user) {
    return hal_memory_user_copy(s, va, buffer, bytes, to_user);
}
void address_space_activate(uint64_t token) {
    hal_interrupt_state_t state = hal_interrupt_save();
    if (!token) token = address_space_kernel_root();
    KASSERT(token && !(token & HAL_PAGE_MASK));
    if ((x86_read_cr3() & X86_PHYSICAL_MASK) != token) x86_write_cr3(token);
    hal_interrupt_restore(state);
}

bool address_space_translate(struct address_space *space, uint64_t address, struct vmm_mapping *out) {
    struct hal_memory_mapping mapping;
    if (!out || !hal_memory_space_query(space, address, &mapping)) return false;
    *out = (struct vmm_mapping){mapping.physical, mapping.page_size, x86_legacy_permissions(mapping.permissions) |
        ((mapping.permissions & HAL_MEMORY_USER) ? VMM_USER:0)};
    return true;
}
