#ifndef NEXUS_HAL_PAGE_H
#define NEXUS_HAL_PAGE_H
#include <stdint.h>
/* Architecture-selected public geometry; no native page-table layout here. */
#if defined(__x86_64__)
#define HAL_PAGE_SHIFT 12u
#define HAL_PAGE_SIZE (1ull << HAL_PAGE_SHIFT)
#define HAL_PAGE_MASK (HAL_PAGE_SIZE - 1)
#define HAL_USER_ADDRESS_END (1ull << 47)
#else
#error "Memory geometry is not implemented for this architecture"
#endif
_Static_assert((HAL_PAGE_SIZE & HAL_PAGE_MASK) == 0, "Power-of-two page size required");
#endif
