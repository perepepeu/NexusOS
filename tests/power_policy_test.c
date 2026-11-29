#include <assert.h>
#include <stdio.h>
#include <power.h>
#include <hal/power_backend.h>
#include <hal/interrupts.h>
#include <vfs.h>
#include <i18n.h>
#include <log.h>
static unsigned depth,syncs,calls,warnings;
static enum vfs_error sync_error;
static enum hal_device_error outcome=HAL_DEVICE_IO;
void process_preempt_disable(void) { assert(!depth);++depth; }
void process_preempt_enable(void) { assert(depth==1);--depth; }
enum vfs_error vfs_sync_all(void) {
    assert(depth==1 && hal_interrupts_enabled());++syncs;
    assert(power_reboot_result()==HAL_DEVICE_BUSY);return sync_error;
}
const char *ui_vfs_error(enum vfs_error error) { assert(error==sync_error);return "sync error"; }
const char *msg(enum message_id id) { assert(id==M_POWER_SYNC_REBOOT || id==M_POWER_SYNC_SHUTDOWN);return "sync %s"; }
void log_write(enum log_level level,const char *module,const char *format,...) {
    (void)module;(void)format;if(level==LOG_WARN)++warnings;
}
static enum hal_device_error machine(void *context) {
    (void)context;assert(depth==1 && syncs==calls+1 && hal_interrupts_enabled());++calls;
    assert(power_shutdown_result()==HAL_DEVICE_BUSY);return outcome;
}
void platform_power_init(const struct boot_info *boot) {
    (void)boot;
    struct hal_power_backend b={.info={.reboot=true,.shutdown=true,.reboot_source="mock",.shutdown_source="mock"},
        .reboot=machine,.shutdown=machine};assert(hal_power_backend_install(&b));
}
int main(void) {
    power_init(NULL);
    assert(power_reboot_result()==HAL_DEVICE_IO && !depth && syncs==1);
    sync_error=VFS_IO;assert(power_shutdown_result()==HAL_DEVICE_IO && !depth && warnings==1);
    sync_error=VFS_CONTEXT;assert(!power_shutdown() && !depth && warnings==1);
    sync_error=VFS_OK;outcome=HAL_DEVICE_OK;assert(power_reboot() && !depth);
    outcome=HAL_DEVICE_TIMEOUT;assert(power_reboot_result()==HAL_DEVICE_TIMEOUT && !depth);
    outcome=HAL_DEVICE_UNSUPPORTED;assert(power_shutdown_result()==HAL_DEVICE_UNSUPPORTED && !depth);
    hal_interrupt_disable();assert(power_reboot_result()==HAL_DEVICE_CONTEXT);
    assert(power_shutdown_result()==HAL_DEVICE_CONTEXT && calls==6 && syncs==6 && !depth);
    assert(!hal_interrupts_enabled());hal_interrupt_enable();
    assert(power_shutdown_result()==HAL_DEVICE_UNSUPPORTED && calls==7 && !depth);
    puts("OK: sync before power, warnings, context and preemption restored on return");
}
