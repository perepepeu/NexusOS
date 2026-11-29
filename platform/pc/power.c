#include <timer.h>
#include <ui.h>
#include <stddef.h>
#include <platform/firmware.h>
#include <interrupts.h>
#include <io.h>
#include <log.h>
#include <power.h>
#include <process.h>
#include <vfs.h>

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

void power_init(const struct boot_info *boot) {
    struct platform_firmware_reader reader={firmware_map,(void *)boot,boot ? boot->firmware.acpi_rsdp:0};
    bool found=platform_acpi_discover(boot ? &reader:NULL,&acpi);
    if(found)log_info("power","ACPI: reset=%s S5=%s",acpi.reset_port ? "IO":"PS/2 fallback",acpi.sleep_supported ? "pronto":"indisponivel");
    else log_warn("power","ACPI ausente ou formato nao suportado; shutdown indisponivel.");
}
static void flush_serial(void) {
    for (unsigned int i = 0; i < 1000000; ++i) if (inb(0x3fd) & 0x40) return;
}

static bool reboot_unlocked(void) {
    log_info("power", msg(M_POWER_REBOOT)); flush_serial();
    if (acpi.reset_port) {
        log_info("power", msg(M_POWER_RESET)); flush_serial();
        outb(acpi.reset_port, acpi.reset_value);
        timer_wait(10);
    }
    log_warn("power", msg(M_POWER_RESET_FALLBACK)); flush_serial();
    for (unsigned int i = 0; i < 1000000; ++i) {
        if (!(inb(0x64) & 2)) { outb(0x64, 0xfe); timer_wait(10); break; }
    }
    log_error("power", msg(M_POWER_REBOOT_FAILED));
    return false;
}

static bool shutdown_unlocked(void) {
    if (!acpi.sleep_supported) { log_error("power", msg(M_POWER_S5_UNAVAILABLE)); return false; }
    if (!(inw(acpi.pm1a) & 1)) {
        if (!acpi.smi_port || !acpi.acpi_enable) return false;
        outb(acpi.smi_port, acpi.acpi_enable);
        unsigned int i;
        for (i = 0; i < 100 && !(inw(acpi.pm1a) & 1); ++i) timer_wait(1);
        if (i == 100) { log_error("power", msg(M_POWER_TIMEOUT)); return false; }
    }
    log_info("power", msg(M_POWER_SHUTDOWN)); flush_serial();
    outw(acpi.pm1a, (inw(acpi.pm1a) & ~0x3c00u) | ((uint16_t)acpi.sleep_a << 10) | (1u << 13));
    if (acpi.pm1b) outw(acpi.pm1b, (inw(acpi.pm1b) & ~0x3c00u) | ((uint16_t)acpi.sleep_b << 10) | (1u << 13));
    timer_wait(10);
    log_error("power", msg(M_POWER_SHUTDOWN_FAILED));
    return false;
}
bool power_reboot(void) {
    process_preempt_disable();
    enum vfs_error sync=vfs_sync_all(); if(sync && sync!=VFS_CONTEXT) log_warn("power",msg(M_POWER_SYNC_REBOOT),ui_vfs_error(sync));
    bool result = reboot_unlocked(); process_preempt_enable(); return result;
}
bool power_shutdown(void) {
    process_preempt_disable();
    enum vfs_error sync=vfs_sync_all(); if(sync && sync!=VFS_CONTEXT) log_warn("power",msg(M_POWER_SYNC_SHUTDOWN),ui_vfs_error(sync));
    bool result = shutdown_unlocked(); process_preempt_enable(); return result;
}
