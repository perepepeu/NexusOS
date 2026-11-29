#ifndef NEXUS_PLATFORM_FIRMWARE_H
#define NEXUS_PLATFORM_FIRMWARE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
struct platform_firmware_reader { const uint8_t *(*map)(void *,uint64_t,size_t);void *context;uint64_t rsdp; };
struct platform_acpi_power {
    uint16_t reset_port,pm1a,pm1b,smi_port;
    uint8_t reset_value,acpi_enable,sleep_a,sleep_b;
    bool sleep_supported;
};
bool platform_acpi_discover(const struct platform_firmware_reader *,struct platform_acpi_power *);
#endif
