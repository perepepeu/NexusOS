#ifndef NEXUS_PLATFORM_POWER_H
#define NEXUS_PLATFORM_POWER_H
#include <boot_info.h>
#include <platform/firmware.h>
#include <hal/machine_io.h>
void platform_power_init(const struct boot_info *);
enum hal_device_error platform_power_s5(const struct platform_acpi_power *,const struct hal_machine_io *);
#endif
