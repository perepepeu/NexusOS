#include <hal/mmio.h>
#include <hal/atomic.h>
static enum hal_device_error validate(const struct hal_mmio_region *r,size_t offset,size_t width) {
    if(!r || !r->base)return HAL_DEVICE_NO_DEVICE;
    uintptr_t base=(uintptr_t)r->base;
    if(r->bytes>UINTPTR_MAX-base || offset>r->bytes || width>r->bytes-offset)return HAL_DEVICE_RANGE;
    return (base+offset)&(width-1) ? HAL_DEVICE_ARGUMENT:HAL_DEVICE_OK;
}
#define HAL_MMIO_DEFINE(bits,type) \
enum hal_device_error hal_mmio_read##bits(const struct hal_mmio_region *r,size_t offset,type *out) { \
    if(!out)return HAL_DEVICE_ARGUMENT; \
    enum hal_device_error e=validate(r,offset,sizeof(type));if(e)return e; \
    hal_memory_barrier();*out=*(volatile type *)((uintptr_t)r->base+offset);hal_memory_barrier();return HAL_DEVICE_OK; \
} \
enum hal_device_error hal_mmio_write##bits(const struct hal_mmio_region *r,size_t offset,type value) { \
    enum hal_device_error e=validate(r,offset,sizeof(type));if(e)return e; \
    hal_memory_barrier();*(volatile type *)((uintptr_t)r->base+offset)=value;hal_memory_barrier();return HAL_DEVICE_OK; \
}
HAL_MMIO_DEFINE(8,uint8_t)
HAL_MMIO_DEFINE(16,uint16_t)
HAL_MMIO_DEFINE(32,uint32_t)
#undef HAL_MMIO_DEFINE
