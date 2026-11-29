#include <hal/power_backend.h>
#include <hal/interrupts.h>
static struct hal_power_backend backend;
static bool ready,busy;
bool hal_power_backend_install(const struct hal_power_backend *source) {
    if(!source || (source->info.reboot && (!source->reboot || !source->info.reboot_source)) ||
        (source->info.shutdown && (!source->shutdown || !source->info.shutdown_source)))return false;
    hal_interrupt_state_t state=hal_interrupt_save();bool ok=!ready && !busy;
    if(ok) { backend=*source;backend.info.ready=true;ready=true; }
    hal_interrupt_restore(state);return ok;
}
bool hal_power_info(struct hal_power_info *out) {
    if(!out)return false;
    hal_interrupt_state_t state=hal_interrupt_save();
    *out=ready ? backend.info:(struct hal_power_info){0};
    hal_interrupt_restore(state);return true;
}
static enum hal_device_error operate(enum hal_power_action action) {
    if(!hal_interrupts_enabled())return HAL_DEVICE_CONTEXT;
    hal_interrupt_state_t state=hal_interrupt_save();
    if(busy) { hal_interrupt_restore(state);return HAL_DEVICE_BUSY; }
    if(!ready) { hal_interrupt_restore(state);return HAL_DEVICE_UNSUPPORTED; }
    bool supported=action==HAL_POWER_REBOOT ? backend.info.reboot:backend.info.shutdown;
    enum hal_device_error (*call)(void *)=action==HAL_POWER_REBOOT ? backend.reboot:backend.shutdown;
    busy=true;hal_interrupt_restore(state);
    enum hal_device_error result=HAL_DEVICE_UNSUPPORTED;
    if(supported)result=call(backend.context);
    else if(backend.unsupported)backend.unsupported(backend.context,action);
    state=hal_interrupt_save();busy=false;hal_interrupt_restore(state);return result;
}
enum hal_device_error hal_power_reboot(void) { return operate(HAL_POWER_REBOOT); }
enum hal_device_error hal_power_shutdown(void) { return operate(HAL_POWER_SHUTDOWN); }
