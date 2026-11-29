#include <platform/pci.h>
enum hal_device_error platform_pci_enumerate_with(platform_pci_reader read,void *source,platform_pci_visitor visit,void *context) {
    if(!read || !visit)return HAL_DEVICE_ARGUMENT;
    for(unsigned int bus=0;bus<256;++bus)for(unsigned int slot=0;slot<32;++slot) {
        if((read(source,bus,slot,0,0)&0xffff)==0xffff)continue;
        unsigned int functions=(read(source,bus,slot,0,12)&0x800000) ? 8:1;
        for(unsigned int fn=0;fn<functions;++fn) {
            uint32_t id=read(source,bus,slot,fn,0);if((id&0xffff)==0xffff)continue;
            uint32_t kind=read(source,bus,slot,fn,8);
            struct platform_pci_function device={bus,slot,fn,id,kind>>24,(kind>>16)&255,(kind>>8)&255};
            if(!visit(&device,context))return HAL_DEVICE_OK;
        }
    }
    return HAL_DEVICE_OK;
}
