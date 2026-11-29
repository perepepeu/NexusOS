#ifndef NEXUS_HAL_MMIO_H
#define NEXUS_HAL_MMIO_H
#include <hal/device.h>
/* Trusted, already mapped device memory with architecture-appropriate cache
 * attributes. This API neither maps physical memory nor drains posted writes. */
struct hal_mmio_region { volatile void *base;size_t bytes; };
#define HAL_MMIO_DECLARE(bits,type) \
enum hal_device_error hal_mmio_read##bits(const struct hal_mmio_region *,size_t,type *); \
enum hal_device_error hal_mmio_write##bits(const struct hal_mmio_region *,size_t,type);
HAL_MMIO_DECLARE(8,uint8_t)
HAL_MMIO_DECLARE(16,uint16_t)
HAL_MMIO_DECLARE(32,uint32_t)
#undef HAL_MMIO_DECLARE
#endif
