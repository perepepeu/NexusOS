#include <platform/power.h>
#include <hal/power_backend.h>
#include <timer.h>
#include <io.h>
#include <i18n.h>
#include <log.h>
#include <stddef.h>

static struct platform_acpi_power acpi;
static const uint8_t *firmware_map(void *context,uint64_t physical,size_t size) {
    const struct boot_info *boot=context;
    const struct boot_memory_map *memory_map=&boot->memory;
    uint64_t direct_map=boot->direct_map_offset;
    if (!physical || !size || !memory_map->regions || memory_map->count > MEMORY_MAX_REGIONS ||
            physical > UINT64_MAX - size || physical + size > UINT64_MAX - direct_map) return 0;
    uint64_t cursor = physical, end = physical + size;
    while (cursor < end) {
        uint64_t next = cursor;
        for (uint64_t i = 0; i < memory_map->count; ++i) {
            const struct memory_region *entry = &memory_map->regions[i];
            if (entry->category != MEMORY_ACPI && entry->category != MEMORY_NVS &&
                    !(entry->category == MEMORY_RESERVED && (entry->attributes & MEMORY_REGION_FIRMWARE_MAPPED))) continue;
            if (entry->base <= cursor && entry->length <= UINT64_MAX - entry->base &&
                    cursor < entry->base + entry->length) { next = entry->base + entry->length; break; }
        }
        if (next == cursor) return 0;
        cursor = next < end ? next : end;
    }
    return (const uint8_t *)(uintptr_t)(direct_map + physical);
}

static uint8_t read8(void *context,uint16_t port) { (void)context;return inb(port); }
static uint16_t read16(void *context,uint16_t port) { (void)context;return inw(port); }
static void write8(void *context,uint16_t port,uint8_t value) { (void)context;outb(port,value); }
static void write16(void *context,uint16_t port,uint16_t value) { (void)context;outw(port,value); }
static void wait_ticks(void *context,uint64_t ticks) { (void)context;timer_wait(ticks); }
static void drain(void *context) {
    (void)context;
    for(unsigned int i=0;i<1000000;++i)if(inb(0x3fd)&0x40)return;
}
static void notify(void *context,enum hal_machine_event event) {
    (void)context;
    switch(event) {
    case HAL_MACHINE_REBOOT_REQUEST:log_info("power",msg(M_POWER_REBOOT));break;
    case HAL_MACHINE_RESET_FIRMWARE:log_info("power",msg(M_POWER_RESET));break;
    case HAL_MACHINE_RESET_FALLBACK:log_warn("power",msg(M_POWER_RESET_FALLBACK));break;
    case HAL_MACHINE_REBOOT_FAILED:log_error("power",msg(M_POWER_REBOOT_FAILED));break;
    case HAL_MACHINE_SHUTDOWN_UNSUPPORTED:log_error("power",msg(M_POWER_S5_UNAVAILABLE));break;
    case HAL_MACHINE_ENABLE_TIMEOUT:log_error("power",msg(M_POWER_TIMEOUT));break;
    case HAL_MACHINE_SHUTDOWN_REQUEST:log_info("power",msg(M_POWER_SHUTDOWN));break;
    case HAL_MACHINE_SHUTDOWN_FAILED:log_error("power",msg(M_POWER_SHUTDOWN_FAILED));break;
    }
}
static const struct hal_machine_io io={read8,read16,write8,write16,wait_ticks,drain,notify,NULL};
static enum hal_device_error reboot(void *context) {
    const struct platform_acpi_power *config=context;
    const struct hal_machine_reset reset={config->reset_port,config->reset_value};
    return hal_machine_reboot(&reset,&io);
}
static enum hal_device_error shutdown(void *context) { return platform_power_s5(context,&io); }
static void unsupported(void *context,enum hal_power_action action) {
    (void)context;
    if(action==HAL_POWER_SHUTDOWN)notify(NULL,HAL_MACHINE_SHUTDOWN_UNSUPPORTED);
}
void platform_power_init(const struct boot_info *boot) {
    static bool initialized;
    if(initialized)return;
    struct platform_firmware_reader reader={firmware_map,(void *)boot,boot ? boot->firmware.acpi_rsdp:0};
    bool found=platform_acpi_discover(boot ? &reader:NULL,&acpi);
    if(found)log_info("power","ACPI: reset=%s S5=%s",acpi.reset_port ? "IO":"PS/2 fallback",acpi.sleep_supported ? "pronto":"indisponivel");
    else log_warn("power","ACPI ausente ou formato nao suportado; shutdown indisponivel.");
    const struct hal_power_backend backend={
        .info={.reboot=true,.shutdown=acpi.sleep_supported,
            .reboot_source=acpi.reset_port ? "ACPI + PS/2":"PS/2",
            .shutdown_source=acpi.sleep_supported ? "ACPI S5":NULL},
        .reboot=reboot,.shutdown=shutdown,.unsupported=unsupported,.context=&acpi
    };
    initialized=hal_power_backend_install(&backend);
    if(!initialized)log_error("power","Falha ao registrar backend de energia.");
}
