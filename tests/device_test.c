#include <hal/device.h>
#include <hal/interrupts.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    assert(!hal_device_count() && !hal_device_register(NULL,HAL_DEVICE_SERIAL,HAL_DEVICE_PLATFORM));
    char name[HAL_DEVICE_NAME+1];memset(name,'x',sizeof name);name[HAL_DEVICE_NAME]=0;
    assert(!hal_device_register(name,HAL_DEVICE_SERIAL,HAL_DEVICE_PLATFORM));
    strcpy(name,"uart");hal_device_id id=hal_device_register(name,HAL_DEVICE_SERIAL,HAL_DEVICE_PLATFORM);name[0]='x';
    struct hal_device_info info;assert(id && hal_device_find("uart",&info) && !strcmp(info.name,"uart"));
    assert(info.state==HAL_DEVICE_UNINITIALIZED && info.error==HAL_DEVICE_OK);
    assert(!hal_device_register("uart",HAL_DEVICE_SERIAL,HAL_DEVICE_PLATFORM) && hal_device_count()==1);
    assert(!hal_device_set_state(id,HAL_DEVICE_READY,HAL_DEVICE_OK));
    assert(hal_device_set_state(id,HAL_DEVICE_INITIALIZING,HAL_DEVICE_OK));
    assert(!hal_device_set_state(id,HAL_DEVICE_READY,HAL_DEVICE_TIMEOUT));
    assert(hal_device_set_state(id,HAL_DEVICE_READY,HAL_DEVICE_OK));
    assert(hal_device_set_state(id,HAL_DEVICE_FAILED,HAL_DEVICE_TIMEOUT));
    assert(!hal_device_set_state(id,HAL_DEVICE_READY,HAL_DEVICE_OK));
    assert(hal_device_set_state(id,HAL_DEVICE_INITIALIZING,HAL_DEVICE_OK));
    assert(hal_device_set_state(id,HAL_DEVICE_UNAVAILABLE,HAL_DEVICE_NO_DEVICE));
    assert(!hal_device_info(0,&info) && !hal_device_info(id,NULL) && !hal_device_set_state(0,HAL_DEVICE_FAILED,HAL_DEVICE_IO));
    assert(hal_interrupts_enabled());hal_interrupt_disable();
    assert(hal_device_info(id,&info) && info.error==HAL_DEVICE_NO_DEVICE && !hal_interrupts_enabled());
    hal_interrupt_enable();
    for(unsigned int i=1;i<HAL_DEVICE_MAX;++i) { snprintf(name,sizeof name,"future%u",i);assert(hal_device_register(name,HAL_DEVICE_OTHER,HAL_DEVICE_VIRTUAL)); }
    assert(!hal_device_register("overflow",HAL_DEVICE_OTHER,HAL_DEVICE_USB) && hal_device_count()==HAL_DEVICE_MAX);
    assert(hal_interrupts_enabled());
    puts("OK: catalogo, copia de nomes, IDs, transicoes, erros, limites e preservacao de IRQ.");
}
