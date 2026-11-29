#include <platform/pci.h>
#include <hal/interrupts.h>
#include <assert.h>
#include <stdio.h>
static uint32_t selected,command=0xabcd0004;
static unsigned int writes,visits;
static bool stop;
static uint32_t config(void *context,unsigned int b,unsigned int s,unsigned int f,unsigned int reg) {
    (void)context;assert(b<256 && s<32 && f<8 && reg<=252 && !(reg&3));
    if(b==0 && s==1 && (f==0 || f==3)) {
        if(reg==0)return 0x12348086;
        if(reg==12)return 0x800000;
        if(reg==8)return 0x01018000;
        if(reg==4)return command;
        return 0;
    }
    if(b==255 && s==31 && (f==0 || f==7)) {
        if(reg==0)return 0x56781234;
        if(reg==12)return 0x800000;
        if(reg==8)return 0x02000000;
        return 0;
    }
    return UINT32_MAX;
}
void outl(uint16_t port,uint32_t value) { assert(port==0xcf8 && !hal_interrupts_enabled());selected=value; }
uint32_t inl(uint16_t port) { assert(port==0xcfc && !hal_interrupts_enabled());return config(NULL,(selected>>16)&255,(selected>>11)&31,(selected>>8)&7,selected&252); }
uint16_t inw(uint16_t port) { return (uint16_t)inl(port); }
void outw(uint16_t port,uint16_t value) { assert(port==0xcfc && (selected&252)==4 && !hal_interrupts_enabled());command=(command&0xffff0000u)|value;++writes; }
static bool visit(const struct platform_pci_function *d,void *context) {
    assert(context==&visits);++visits;
    if(d->bus==0)assert(d->slot==1 && (d->function==0 || d->function==3) && d->class_code==1 && d->subclass==1 && d->interface==0x80);
    else assert(d->bus==255 && d->slot==31 && (d->function==0 || d->function==7));
    return !stop;
}
int main(void) {
    assert(platform_pci_enumerate_with(config,NULL,visit,&visits)==HAL_DEVICE_OK && visits==4);
    visits=0;stop=true;assert(platform_pci_enumerate_with(config,NULL,visit,&visits)==HAL_DEVICE_OK && visits==1);
    assert(platform_pci_enumerate_with(NULL,NULL,visit,NULL)==HAL_DEVICE_ARGUMENT);
    assert(platform_pci_read(256,0,0,0)==UINT32_MAX && !writes);
    assert(platform_pci_enable_io(0,1,0)==HAL_DEVICE_OK && command==0xabcd0005 && writes==1);
    assert(platform_pci_enable_io(0,2,0)==HAL_DEVICE_NO_DEVICE && writes==1);
    assert(platform_pci_enable_io(0,32,0)==HAL_DEVICE_ARGUMENT && writes==1);
    assert(hal_interrupts_enabled());hal_interrupt_disable();
    assert(platform_pci_read(0,1,0,0)==0x12348086 && !hal_interrupts_enabled());
    puts("OK: PCI multifuncao, limites B/S/F, parada, ausencia, command/status W1C e IRQ.");
}
