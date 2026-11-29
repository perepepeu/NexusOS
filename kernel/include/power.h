#ifndef NEXUS_POWER_H
#define NEXUS_POWER_H
#include <stdbool.h>
#include <stdint.h>
#include <boot_info.h>
#include <hal/power.h>
void power_init(const struct boot_info *);
/* Filesystem sync and scheduling policy, then HAL; task context, IRQs enabled. */
enum hal_device_error power_reboot_result(void);
enum hal_device_error power_shutdown_result(void);
bool power_reboot(void);
bool power_shutdown(void);
#endif
