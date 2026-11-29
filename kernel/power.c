#include <power.h>
#include <platform/power.h>
#include <hal/interrupts.h>
#include <process.h>
#include <vfs.h>
#include <ui.h>
#include <log.h>
static bool busy;
void power_init(const struct boot_info *boot) {
    platform_power_init(boot);
    struct hal_power_info info;
    if(hal_power_info(&info))log_info("power","HAL energia: reboot=%s shutdown=%s",info.reboot ? "disponivel":"indisponivel",info.shutdown ? "disponivel":"indisponivel");
}
static enum hal_device_error operate(bool shutdown) {
    if(!hal_interrupts_enabled())return HAL_DEVICE_CONTEXT;
    hal_interrupt_state_t flags=hal_interrupt_save();
    if(busy) { hal_interrupt_restore(flags);return HAL_DEVICE_BUSY; }
    busy=true;hal_interrupt_restore(flags);
    process_preempt_disable();
    enum vfs_error sync=vfs_sync_all();
    if(sync && sync!=VFS_CONTEXT)log_warn("power",msg(shutdown ? M_POWER_SYNC_SHUTDOWN:M_POWER_SYNC_REBOOT),ui_vfs_error(sync));
    enum hal_device_error result=shutdown ? hal_power_shutdown():hal_power_reboot();
    flags=hal_interrupt_save();busy=false;hal_interrupt_restore(flags);
    process_preempt_enable();return result;
}
enum hal_device_error power_reboot_result(void) { return operate(false); }
enum hal_device_error power_shutdown_result(void) { return operate(true); }
bool power_reboot(void) { return power_reboot_result()==HAL_DEVICE_OK; }
bool power_shutdown(void) { return power_shutdown_result()==HAL_DEVICE_OK; }
