#ifndef NEXUS_HAL_EXECUTABLE_H
#define NEXUS_HAL_EXECUTABLE_H
#include <hal/memory.h>
/* ELF format facts, independent of the host compiler's structure layout. */
struct hal_executable_format {
    unsigned int elf_class, byte_order, osabi, abi_version;
    uint16_t machine;
    uint32_t flags;
};
bool hal_executable_supported(const struct hal_executable_format *);
/* Inactive, exclusively owned space with an already mapped RW/USER stack.
 * name_bytes includes NUL; output changes only on success. No frame allocation. */
bool hal_executable_stack_initialize(struct address_space *, hal_virt_addr_t entry,
    hal_virt_addr_t stack_base, size_t stack_bytes, const char *name, size_t name_bytes,
    hal_virt_addr_t *initial_stack);
#endif
