#ifndef NEXUS_HAL_TYPES_H
#define NEXUS_HAL_TYPES_H
#include <stdint.h>
typedef uint64_t hal_phys_addr_t;
typedef uintptr_t hal_virt_addr_t;
typedef uint32_t hal_cpu_id_t;
#define HAL_BOOT_CPU_ID ((hal_cpu_id_t)0)
#endif
