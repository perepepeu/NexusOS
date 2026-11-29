#ifndef NEXUS_BOOT_CONTEXT_H
#define NEXUS_BOOT_CONTEXT_H
#include <stdbool.h>
#include <boot/limine.h>
/* Transitional boot adapter; response storage remains bootloader-owned. */
struct boot_context {
    struct limine_framebuffer_response *framebuffer;
    struct limine_bootloader_info_response *bootloader_info;
    struct limine_hhdm_response *hhdm;
    struct limine_executable_address_response *executable_address;
    struct limine_rsdp_response *rsdp;
    struct limine_memmap_response *memory_map;
    struct limine_module_response *modules;
};
bool boot_option(const char *option);
void boot_prepare(struct boot_context *out);
#endif
