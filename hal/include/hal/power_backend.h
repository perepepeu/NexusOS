#ifndef NEXUS_HAL_POWER_BACKEND_H
#define NEXUS_HAL_POWER_BACKEND_H
#include <hal/power.h>
struct hal_power_backend {
    struct hal_power_info info;
    enum hal_device_error (*reboot)(void *);
    enum hal_device_error (*shutdown)(void *);
    void (*unsupported)(void *,enum hal_power_action); /* Diagnostics only. */
    void *context;
};
/* Install once at boot. Backend is copied; context and source strings remain
 * live for the boot. IRQ state is preserved; no replacement/hotplug/SMP. */
bool hal_power_backend_install(const struct hal_power_backend *);
#endif
