#ifndef NEXUS_ADDRESS_SPACE_H
#define NEXUS_ADDRESS_SPACE_H
#include <vmm.h>
#include <hal/memory.h>
#include <stddef.h>
enum { USER_SPACE_MAX_PAGES = 64 };
#define USER_ADDRESS_END (HAL_USER_ADDRESS_END)
#define USER_CODE_BASE 0x400000ull
#define USER_DATA_BASE 0x600000ull
#define USER_STACK_BASE 0x800000ull
#define USER_STACK_TOP (USER_STACK_BASE + 4 * HAL_PAGE_SIZE)
bool address_user_check(struct address_space *, uint64_t, size_t, bool);
bool address_user_copy(struct address_space *, uint64_t, void *, size_t, bool);
bool address_space_translate(struct address_space *, uint64_t, struct vmm_mapping *);
bool address_space_create(struct address_space *);
uint64_t address_space_alloc(struct address_space *, uint64_t va, unsigned int flags);
bool address_space_copy(struct address_space *, uint64_t va, void *buffer, size_t bytes, bool to_user);
bool address_space_destroy(struct address_space *);
uint64_t address_space_kernel_root(void);
void address_space_activate(uint64_t root);
#endif
