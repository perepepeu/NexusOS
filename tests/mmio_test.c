#include <hal/mmio.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    _Alignas(16) unsigned char bytes[48];memset(bytes,0xa5,sizeof bytes);
    struct hal_mmio_region region={bytes+16,16};uint32_t v32=123;uint16_t v16;uint8_t v8;
    assert(hal_mmio_write32(&region,0,0x12345678)==HAL_DEVICE_OK && hal_mmio_read32(&region,0,&v32)==HAL_DEVICE_OK && v32==0x12345678);
    assert(hal_mmio_write16(&region,4,0xabcd)==HAL_DEVICE_OK && hal_mmio_read16(&region,4,&v16)==HAL_DEVICE_OK && v16==0xabcd);
    assert(hal_mmio_write8(&region,15,0xef)==HAL_DEVICE_OK && hal_mmio_read8(&region,15,&v8)==HAL_DEVICE_OK && v8==0xef);
    for(unsigned int i=0;i<16;++i)assert(bytes[i]==0xa5 && bytes[32+i]==0xa5);
    v32=123;assert(hal_mmio_read32(&region,13,&v32)==HAL_DEVICE_RANGE && v32==123);
    assert(hal_mmio_write32(&region,1,0)==HAL_DEVICE_ARGUMENT);
    assert(hal_mmio_read32(&region,0,NULL)==HAL_DEVICE_ARGUMENT);
    assert(hal_mmio_write8(&region,SIZE_MAX,0)==HAL_DEVICE_RANGE);
    region.base=(void *)(uintptr_t)(UINTPTR_MAX-3);region.bytes=8;
    assert(hal_mmio_read32(&region,0,&v32)==HAL_DEVICE_RANGE);
    assert(hal_mmio_read32(NULL,0,&v32)==HAL_DEVICE_NO_DEVICE);
    puts("OK: MMIO 8/16/32, alinhamento, overflow, limites e canarios sem acesso invalido.");
}
