#include <platform/pci.h>
#include <io.h>
static uint32_t pci_address(unsigned int bus,unsigned int slot,unsigned int fn,unsigned int reg) {
    return 0x80000000u|(bus<<16)|(slot<<11)|(fn<<8)|(reg&0xfc);
}
uint32_t platform_pci_read(unsigned int b,unsigned int s,unsigned int f,unsigned int reg) {
    if(b>=256 || s>=32 || f>=8 || reg>252 || (reg&3))return UINT32_MAX;
    uint64_t flags=irq_save(); outl(0xcf8,pci_address(b,s,f,reg)); uint32_t value=inl(0xcfc); irq_restore(flags); return value;
}
enum hal_device_error platform_pci_enable_io(unsigned int b,unsigned int s,unsigned int f) {
    if(b>=256 || s>=32 || f>=8)return HAL_DEVICE_ARGUMENT;
    if((platform_pci_read(b,s,f,0)&0xffff)==0xffff)return HAL_DEVICE_NO_DEVICE;
    uint64_t flags=irq_save(); outl(0xcf8,pci_address(b,s,f,4)); uint16_t command=inw(0xcfc);
    outw(0xcfc,command|1); irq_restore(flags); /* Do not write PCI status W1C bits. */
    return (platform_pci_read(b,s,f,4)&1) ? HAL_DEVICE_OK:HAL_DEVICE_IO;
}
static uint32_t read_config(void *context,unsigned int b,unsigned int s,unsigned int f,unsigned int reg) {
    (void)context;return platform_pci_read(b,s,f,reg);
}
enum hal_device_error platform_pci_enumerate(platform_pci_visitor visit,void *context) {
    return platform_pci_enumerate_with(read_config,NULL,visit,context);
}
