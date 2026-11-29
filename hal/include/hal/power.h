#ifndef NEXUS_HAL_POWER_H
#define NEXUS_HAL_POWER_H
#include <hal/device.h>
enum hal_power_action { HAL_POWER_REBOOT,HAL_POWER_SHUTDOWN };
struct hal_power_info {
    bool ready,reboot,shutdown;
    const char *reboot_source,*shutdown_source;
};
bool hal_power_info(struct hal_power_info *);
/* Task context with IRQs enabled. Success normally never returns; a returning
 * backend reports UNSUPPORTED, CONTEXT, BUSY, TIMEOUT or IO as applicable.
 * These low-level calls do not synchronize filesystems. */
enum hal_device_error hal_power_reboot(void);
enum hal_device_error hal_power_shutdown(void);
#endif
