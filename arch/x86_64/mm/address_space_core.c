#include <arch/paging.h>
#include <hal/interrupts.h>
#define PRESENT X86_PTE_PRESENT
#define WRITE X86_PTE_WRITE
#define USER X86_PTE_USER
#define HUGE X86_PTE_HUGE
#define NX X86_PTE_NX

static bool flags_valid(unsigned int flags) {
    return !(flags & ~(VMM_WRITE | VMM_EXEC)) && flags != (VMM_WRITE | VMM_EXEC);
}
bool address_core_create(struct x86_address_space *s, const struct hal_memory_ops *ops, void *context, uint64_t kernel, uint64_t mask) {
    if (!s || s->ready || !ops || !ops->allocate || !ops->release || !ops->access || !ops->flush ||
            !ops->invalidate || !kernel || (kernel & ~mask)) return false;
    uint64_t *source = ops->access(context, kernel);
    if (!source) return false;
    uint64_t root = ops->allocate(context);
    if (!root) return false;
    uint64_t *target = ops->access(context, root);
    if ((root & ~mask) || !target) { ops->release(context, root); return false; }
    /* Nao herda mapas baixos/identidade. Kernel/HHDM/IRQ ficam supervisor em
     * todos os espacos; os descendentes da metade alta sao compartilhados. */
    for (unsigned int i = 0; i < 512; ++i) target[i] = i < 256 ? 0 : source[i] & ~USER;
    *s = (struct x86_address_space){.ops = *ops, .context = context, .root = root,
        .physical_mask = mask, .tables = 1, .ready = true};
    return true;
}
bool address_core_map(struct x86_address_space *s, uint64_t va, uint64_t data, unsigned int flags, bool owned) {
    if (!s || !s->ready || va < HAL_PAGE_SIZE || va >= USER_ADDRESS_END || (va & HAL_PAGE_MASK) ||
            !flags_valid(flags) || s->pages >= USER_SPACE_MAX_PAGES || !data ||
            (data & ~s->physical_mask) || !s->ops.access(s->context, data) ||
            (s->ops.allocated && !s->ops.allocated(s->context, data))) return false;
    uint64_t *table = s->ops.access(s->context, s->root);
    uint64_t *parents[3], created[3]; unsigned int count = 0;
    for (unsigned int level = 4; level > 1; --level) {
        if (!table) goto rollback;
        uint64_t *entry = &table[(va >> (12 + 9 * (level - 1))) & 511];
        if (!(*entry & PRESENT)) {
            uint64_t next = s->ops.allocate(s->context);
            if (!next) goto rollback;
            if ((next & ~s->physical_mask) || !s->ops.access(s->context, next)) {
                s->ops.release(s->context, next); goto rollback;
            }
            *entry = next | PRESENT | WRITE | USER;
            parents[count] = entry; created[count++] = next; ++s->tables;
        } else if ((*entry & HUGE) || !(*entry & USER)) goto rollback;
        table = s->ops.access(s->context, *entry & s->physical_mask);
    }
    if (!table || (table[(va >> 12) & 511] & PRESENT)) goto rollback;
    table[(va >> 12) & 511] = data | PRESENT | USER | (owned ? X86_PTE_OWN_DATA : 0) |
        ((flags & VMM_WRITE) ? WRITE : 0) | ((flags & VMM_EXEC) ? 0 : NX);
    ++s->pages; s->ops.invalidate(s->context, va); return true;
rollback:
    for (unsigned int i = count; i; --i) *parents[i - 1] = 0;
    if (count) s->ops.flush(s->context);
    for (unsigned int i = count; i; --i) { s->ops.release(s->context, created[i - 1]); --s->tables; }
    return false;
}
uint64_t address_core_alloc(struct x86_address_space *s, uint64_t va, unsigned int flags) {
    if (!s || !s->ready || va < HAL_PAGE_SIZE || va >= USER_ADDRESS_END || (va & HAL_PAGE_MASK) ||
            !flags_valid(flags) || s->pages >= USER_SPACE_MAX_PAGES) return 0;
    uint64_t data = s->ops.allocate(s->context);
    if (!data) return 0;
    if (address_core_map(s, va, data, flags, true)) return data;
    s->ops.release(s->context, data); return 0;
}
static bool user_path(struct x86_address_space *s, uint64_t va, uint64_t **tables, uint64_t **parents) {
    if (!s || !s->ready || va < HAL_PAGE_SIZE || va >= USER_ADDRESS_END || (va & HAL_PAGE_MASK)) return false;
    tables[0] = s->ops.access(s->context, s->root);
    for (unsigned int level = 0; level < 3; ++level) {
        if (!tables[level]) return false;
        parents[level] = &tables[level][(va >> (39 - 9 * level)) & 511];
        if (!(*parents[level] & PRESENT) || !(*parents[level] & USER) || (*parents[level] & HUGE)) return false;
        tables[level + 1] = s->ops.access(s->context, *parents[level] & s->physical_mask);
    }
    return tables[3] && (tables[3][(va >> 12) & 511] & (PRESENT | USER)) == (PRESENT | USER);
}
bool address_core_protect(struct x86_address_space *s, uint64_t va, unsigned int flags) {
    uint64_t *tables[4], *parents[3];
    if (!flags_valid(flags) || !user_path(s, va, tables, parents)) return false;
    uint64_t *leaf = &tables[3][(va >> 12) & 511];
    *leaf = (*leaf & (s->physical_mask | X86_PTE_OWN_DATA)) | PRESENT | USER |
        ((flags & VMM_WRITE) ? WRITE : 0) | ((flags & VMM_EXEC) ? 0 : NX);
    s->ops.invalidate(s->context, va); return true;
}
bool address_core_unmap(struct x86_address_space *s, uint64_t va, uint64_t *physical) {
    uint64_t *tables[4], *parents[3];
    if (physical) *physical = 0;
    if (!physical || !user_path(s, va, tables, parents)) return false;
    uint64_t *leaf = &tables[3][(va >> 12) & 511]; *physical = *leaf & s->physical_mask;
    *leaf = 0; --s->pages; s->ops.invalidate(s->context, va);
    uint64_t release[3]; unsigned int count = 0;
    for (unsigned int level = 3; level; --level) {
        bool empty = true;
        for (unsigned int i = 0; i < 512; ++i) if (tables[level][i]) { empty = false; break; }
        if (!empty) break;
        release[count++] = *parents[level - 1] & s->physical_mask; *parents[level - 1] = 0;
    }
    if (count) s->ops.flush(s->context);
    for (unsigned int i = 0; i < count; ++i) { s->ops.release(s->context, release[i]); --s->tables; }
    return true;
}
bool address_core_translate(struct x86_address_space *s, uint64_t va, struct vmm_mapping *out) {
    if (!s || !s->ready || !out || (va >> 48) != ((va & (1ull << 47)) ? 0xffff : 0)) return false;
    uint64_t physical = s->root; bool write = true, execute = true, user = true;
    for (unsigned int level = 4; level; --level) {
        uint64_t *table = s->ops.access(s->context, physical);
        if (!table) return false;
        uint64_t entry = table[(va >> (12 + 9 * (level - 1))) & 511];
        if (!(entry & PRESENT)) return false;
        write = write && (entry & WRITE); execute = execute && !(entry & NX); user = user && (entry & USER);
        if (level == 1 || ((level == 3 || level == 2) && (entry & HUGE))) {
            uint64_t size = 1ull << (12 + 9 * (level - 1));
            *out = (struct vmm_mapping){.physical = (entry & s->physical_mask & ~(size - 1)) | (va & (size - 1)),
                .page_size = size, .flags = (write ? VMM_WRITE : 0) | (execute ? VMM_EXEC : 0) | (user ? VMM_USER : 0)};
            return true;
        }
        physical = entry & s->physical_mask;
    }
    return false;
}
bool address_core_copy(struct x86_address_space *s, uint64_t va, void *buffer, size_t bytes, bool to_user) {
    if (!s || !s->ready || va >= USER_ADDRESS_END || bytes > USER_ADDRESS_END - va || (bytes && !buffer)) return false;
    unsigned char *data = buffer;
    while (bytes) {
        struct vmm_mapping mapping;
        if (!address_core_translate(s, va, &mapping) || !(mapping.flags & VMM_USER) || mapping.page_size != 4096) return false;
        unsigned char *page = (unsigned char *)s->ops.access(s->context, mapping.physical & ~4095ull);
        if (!page) return false;
        size_t offset = va & 4095, count = 4096 - offset;
        if (count > bytes) count = bytes;
        for (size_t i = 0; i < count; ++i) {
            if (to_user) page[offset + i] = data[i]; else data[i] = page[offset + i];
        }
        data += count; va += count; bytes -= count;
    }
    return true;
}
bool address_core_user_check(struct x86_address_space *s, uint64_t va, size_t bytes, bool writable) {
    if (!s || !s->ready) return false;
    if (!bytes) return true;
    if (va < 4096 || va >= USER_ADDRESS_END || bytes > USER_ADDRESS_END - va) return false;
    while (bytes) {
        struct vmm_mapping mapping;
        if (!address_core_translate(s, va, &mapping) || !(mapping.flags & VMM_USER) ||
                (writable && !(mapping.flags & VMM_WRITE))) return false;
        size_t count = 4096 - (va & 4095);
        if (count > bytes) count = bytes;
        va += count; bytes -= count;
    }
    return true;
}
bool address_core_user_copy(struct x86_address_space *s, uint64_t va, void *buffer, size_t bytes, bool to_user) {
    if ((bytes && !buffer) || !address_core_user_check(s, va, bytes, to_user)) return false;
    return !bytes || address_core_copy(s, va, buffer, bytes, to_user);
}
static void destroy_table(struct x86_address_space *s, uint64_t physical, unsigned int level) {
    uint64_t *table = s->ops.access(s->context, physical);
    for (unsigned int i = 0; i < 512; ++i) if (table[i] & PRESENT) {
        uint64_t next = table[i] & s->physical_mask;
        if (level == 1) { if (table[i] & X86_PTE_OWN_DATA) s->ops.release(s->context, next); --s->pages; }
        else destroy_table(s, next, level - 1);
        table[i] = 0;
    }
    s->ops.release(s->context, physical); --s->tables;
}
bool address_core_destroy(struct x86_address_space *s, uint64_t active_root) {
    if (!s || !s->ready || s->root == active_root) return false;
    uint64_t *root = s->ops.access(s->context, s->root);
    for (unsigned int i = 0; i < 256; ++i) if (root[i] & PRESENT) {
        destroy_table(s, root[i] & s->physical_mask, 3); root[i] = 0;
    }
    s->ops.release(s->context, s->root);
    *s = (struct x86_address_space){0}; return true;
}

bool hal_memory_space_ready(const struct address_space *space) {
    hal_interrupt_state_t state = hal_interrupt_save();
    const struct x86_address_space *s = x86_space_const(space); bool ready = s && s->ready;
    hal_interrupt_restore(state); return ready;
}
bool hal_memory_space_stats(const struct address_space *space, struct hal_memory_space_stats *out) {
    hal_interrupt_state_t state = hal_interrupt_save(); const struct x86_address_space *s = x86_space_const(space);
    bool ok = s && out;
    if (ok) *out = (struct hal_memory_space_stats){s->pages, s->tables, s->ready};
    hal_interrupt_restore(state); return ok;
}
hal_space_id_t hal_memory_space_id(const struct address_space *space) {
    hal_interrupt_state_t state = hal_interrupt_save(); const struct x86_address_space *s = x86_space_const(space);
    hal_space_id_t id = s && s->ready ? s->root : 0; hal_interrupt_restore(state); return id;
}
bool hal_memory_space_create_with(struct address_space *space, const struct hal_memory_context *context) {
    if (!space || !context || context->physical_address_bits < 32 || context->physical_address_bits > 52) return false;
    hal_interrupt_state_t state = hal_interrupt_save();
    uint64_t mask = ((1ull << context->physical_address_bits) - 1) & ~HAL_PAGE_MASK;
    bool ok = address_core_create(x86_space(space), &context->ops, context->context, context->kernel_space, mask);
    hal_interrupt_restore(state); return ok;
}
bool hal_memory_space_destroy_with(struct address_space *space, hal_space_id_t active) {
    hal_interrupt_state_t state = hal_interrupt_save();
    bool ok = address_core_destroy(x86_space(space), active); hal_interrupt_restore(state); return ok;
}
hal_phys_addr_t hal_memory_space_alloc(struct address_space *space, hal_virt_addr_t address, unsigned int permissions) {
    if (!hal_memory_permissions_valid(permissions, true)) return 0;
    hal_interrupt_state_t state = hal_interrupt_save();
    uint64_t physical = address_core_alloc(x86_space(space), address, x86_legacy_permissions(permissions));
    hal_interrupt_restore(state); return physical;
}
bool hal_memory_space_map(struct address_space *space, hal_virt_addr_t address, hal_phys_addr_t physical, unsigned int permissions) {
    if (!hal_memory_permissions_valid(permissions, true)) return false;
    hal_interrupt_state_t state = hal_interrupt_save();
    bool ok = address_core_map(x86_space(space), address, physical, x86_legacy_permissions(permissions), false);
    hal_interrupt_restore(state); return ok;
}
bool hal_memory_space_unmap(struct address_space *space, hal_virt_addr_t address, hal_phys_addr_t *physical) {
    hal_interrupt_state_t state = hal_interrupt_save();
    bool ok = address_core_unmap(x86_space(space), address, physical); hal_interrupt_restore(state); return ok;
}
bool hal_memory_space_protect(struct address_space *space, hal_virt_addr_t address, unsigned int permissions) {
    if (!hal_memory_permissions_valid(permissions, true)) return false;
    hal_interrupt_state_t state = hal_interrupt_save();
    bool ok = address_core_protect(x86_space(space), address, x86_legacy_permissions(permissions));
    hal_interrupt_restore(state); return ok;
}
bool hal_memory_space_query(struct address_space *space, hal_virt_addr_t address, struct hal_memory_mapping *out) {
    if (!out) return false;
    hal_interrupt_state_t state = hal_interrupt_save(); struct vmm_mapping native;
    bool ok = address_core_translate(x86_space(space), address, &native);
    if (ok) *out = (struct hal_memory_mapping){native.physical, native.page_size, x86_hal_permissions(native.flags)};
    hal_interrupt_restore(state); return ok;
}
bool hal_memory_space_copy(struct address_space *space, hal_virt_addr_t address, void *buffer, size_t bytes, bool to_user) {
    hal_interrupt_state_t state = hal_interrupt_save();
    bool ok = address_core_copy(x86_space(space), address, buffer, bytes, to_user); hal_interrupt_restore(state); return ok;
}
bool hal_memory_user_check(struct address_space *space, hal_virt_addr_t address, size_t bytes, bool writable) {
    hal_interrupt_state_t state = hal_interrupt_save();
    bool ok = address_core_user_check(x86_space(space), address, bytes, writable); hal_interrupt_restore(state); return ok;
}
bool hal_memory_user_copy(struct address_space *space, hal_virt_addr_t address, void *buffer, size_t bytes, bool to_user) {
    hal_interrupt_state_t state = hal_interrupt_save();
    bool ok = address_core_user_copy(x86_space(space), address, buffer, bytes, to_user); hal_interrupt_restore(state); return ok;
}
