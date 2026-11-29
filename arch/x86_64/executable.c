#include <hal/executable.h>
bool hal_executable_supported(const struct hal_executable_format *format) {
    return format && format->elf_class == 2 && format->byte_order == 1 &&
        format->osabi == 0 && format->abi_version == 0 && format->machine == 62 && !format->flags;
}
bool hal_executable_stack_initialize(struct address_space *space, hal_virt_addr_t entry,
        hal_virt_addr_t base, size_t bytes, const char *name, size_t name_bytes,
        hal_virt_addr_t *initial_stack) {
    if (!space || !initial_stack || !name || name_bytes < 2 || name_bytes > 64 || name[name_bytes-1] ||
            entry < HAL_PAGE_SIZE || entry >= HAL_USER_ADDRESS_END || base < HAL_PAGE_SIZE ||
            (base & HAL_PAGE_MASK) || (bytes & HAL_PAGE_MASK) || !bytes ||
            base >= HAL_USER_ADDRESS_END || bytes > HAL_USER_ADDRESS_END - base) return false;
    uint64_t top = base + bytes, arg0 = (top - name_bytes) & ~15ull;
    if (arg0 < base + 10 * sizeof(uint64_t)) return false;
    uint64_t sp = arg0 - 10 * sizeof(uint64_t);
    /* SysV AMD64 entry: argc, argv[0], NULL, envp NULL, AT_PAGESZ,
     * AT_ENTRY and AT_NULL. Entry SP stays 16-byte aligned. */
    uint64_t words[10] = {1, arg0, 0, 0, 6, HAL_PAGE_SIZE, 9, entry, 0, 0};
    if (!hal_memory_user_check(space, base, bytes, true) ||
            !hal_memory_space_copy(space, arg0, (void *)name, name_bytes, true) ||
            !hal_memory_space_copy(space, sp, words, sizeof words, true)) return false;
    *initial_stack = sp; return true;
}
