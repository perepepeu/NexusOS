#ifndef NEXUS_POWER_H
#define NEXUS_POWER_H
#include <stdbool.h>
#include <stdint.h>
#include <boot_info.h>
void power_init(const struct boot_info *);
bool power_reboot(void);
bool power_shutdown(void);
#endif
