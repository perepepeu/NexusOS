#ifndef NEXUS_LIMINE_ADAPTER_H
#define NEXUS_LIMINE_ADAPTER_H
#include <boot/limine.h>
#include <boot_info.h>
struct boot_limine_responses {
    const struct limine_bootloader_info_response *loader;
    const struct limine_executable_cmdline_response *command_line;
    const struct limine_hhdm_response *hhdm;
    const struct limine_executable_address_response *kernel;
    const struct limine_memmap_response *memory;
    const struct limine_framebuffer_response *video;
    const struct limine_module_response *modules;
    const struct limine_firmware_type_response *firmware;
    const struct limine_rsdp_response *rsdp;
    const struct limine_dtb_response *device_tree;
};
struct boot_snapshot {
    struct boot_info info;
    struct memory_region regions[MEMORY_MAX_REGIONS];
    struct boot_framebuffer frames[BOOT_MAX_FRAMEBUFFERS];
    struct boot_module modules[BOOT_MAX_MODULES];
    char loader_name[BOOT_TEXT_MAX],loader_version[BOOT_TEXT_MAX],command_line[BOOT_CMDLINE_MAX];
    char names[BOOT_MAX_MODULES][BOOT_TEXT_MAX],paths[BOOT_MAX_MODULES][BOOT_TEXT_MAX];
};
void boot_limine_memory_convert(const struct limine_memmap_response *,struct memory_region *,struct boot_memory_map *);
bool boot_limine_convert(const struct boot_limine_responses *,struct boot_snapshot *);
#endif
