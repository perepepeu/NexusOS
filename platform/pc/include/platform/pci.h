#ifndef NEXUS_PLATFORM_PCI_H
#define NEXUS_PLATFORM_PCI_H
#include <stdint.h>
uint32_t platform_pci_read(unsigned int bus,unsigned int slot,unsigned int fn,unsigned int reg);
void platform_pci_enable_io(unsigned int bus,unsigned int slot,unsigned int fn);
#endif
