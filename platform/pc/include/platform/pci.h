#ifndef NEXUS_PLATFORM_PCI_H
#define NEXUS_PLATFORM_PCI_H
#include <stdint.h>
#include <hal/device.h>
uint32_t platform_pci_read(unsigned int bus,unsigned int slot,unsigned int fn,unsigned int reg);
enum hal_device_error platform_pci_enable_io(unsigned int bus,unsigned int slot,unsigned int fn);
struct platform_pci_function { unsigned int bus,slot,function;uint32_t id;uint8_t class_code,subclass,interface; };
typedef bool (*platform_pci_visitor)(const struct platform_pci_function *,void *);
typedef uint32_t (*platform_pci_reader)(void *,unsigned int,unsigned int,unsigned int,unsigned int);
enum hal_device_error platform_pci_enumerate_with(platform_pci_reader,void *,platform_pci_visitor,void *);
enum hal_device_error platform_pci_enumerate(platform_pci_visitor,void *);
#endif
