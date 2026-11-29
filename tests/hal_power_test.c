#include <assert.h>
#include <stdio.h>
#include <hal/power_backend.h>
#include <hal/interrupts.h>
static unsigned calls,notifications;
static enum hal_device_error invoke(void *context) {
    assert(context==&calls && hal_interrupts_enabled());++calls;
    assert(hal_power_reboot()==HAL_DEVICE_BUSY);
    assert(hal_power_shutdown()==HAL_DEVICE_BUSY);
    return HAL_DEVICE_IO;
}
static void unsupported(void *context,enum hal_power_action action) {
    assert(context==&calls && action==HAL_POWER_SHUTDOWN);++notifications;
    assert(hal_power_shutdown()==HAL_DEVICE_BUSY);
}
int main(int argc,char **argv) {
    (void)argv;
    struct hal_power_info info;
    assert(!hal_power_info(NULL));assert(hal_power_info(&info) && !info.ready);
    assert(hal_power_reboot()==HAL_DEVICE_UNSUPPORTED);
    assert(!hal_power_backend_install(NULL));
    struct hal_power_backend b={.info={.reboot=true,.reboot_source="reset",.shutdown=argc==1,.shutdown_source="S5"},
        .reboot=invoke,.shutdown=invoke,.unsupported=unsupported,.context=&calls};
    struct hal_power_backend invalid=b;invalid.reboot=NULL;
    assert(!hal_power_backend_install(&invalid));invalid=b;invalid.info.reboot_source=NULL;
    assert(!hal_power_backend_install(&invalid));
    hal_interrupt_disable();assert(hal_power_backend_install(&b));
    assert(!hal_interrupts_enabled());
    assert(hal_power_info(&info) && info.ready && info.reboot && info.shutdown==(argc==1));
    assert(!hal_interrupts_enabled());assert(hal_power_reboot()==HAL_DEVICE_CONTEXT && calls==0);
    hal_interrupt_enable();assert(!hal_power_backend_install(&b));
    b.reboot=NULL;b.context=NULL;b.info.reboot=false; /* Installation copied the descriptor. */
    assert(hal_power_reboot()==HAL_DEVICE_IO && calls==1);
    assert(hal_power_reboot()==HAL_DEVICE_IO && calls==2);
    assert(hal_power_shutdown()==(argc==1 ? HAL_DEVICE_IO:HAL_DEVICE_UNSUPPORTED));
    assert(calls==(argc==1 ? 3u:2u));assert(notifications==(argc==1 ? 0u:1u));
    assert(hal_interrupts_enabled());puts("OK: power capabilities, context, install and reentrancy");
}
