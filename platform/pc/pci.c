#include <platform/pci.h>
#include <io.h>
static uint32_t pci_address(unsigned int bus,unsigned int slot,unsigned int fn,unsigned int reg) {
    return 0x80000000u|(bus<<16)|(slot<<11)|(fn<<8)|(reg&0xfc);
}
uint32_t platform_pci_read(unsigned int b,unsigned int s,unsigned int f,unsigned int reg) {
    uint64_t flags=irq_save(); outl(0xcf8,pci_address(b,s,f,reg)); uint32_t value=inl(0xcfc); irq_restore(flags); return value;
}
void platform_pci_enable_io(unsigned int b,unsigned int s,unsigned int f) {
    uint64_t flags=irq_save(); outl(0xcf8,pci_address(b,s,f,4)); uint16_t command=inw(0xcfc);
    outw(0xcfc,command|1); irq_restore(flags); /* Do not write PCI status W1C bits. */
}
