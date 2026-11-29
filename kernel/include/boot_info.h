#ifndef NEXUS_BOOT_INFO_H
#define NEXUS_BOOT_INFO_H
#include <memory.h>
#include <stddef.h>
enum { BOOT_MAX_FRAMEBUFFERS=16, BOOT_MAX_MODULES=64, BOOT_TEXT_MAX=256, BOOT_CMDLINE_MAX=4096 };
enum boot_firmware_kind { BOOT_FIRMWARE_UNKNOWN, BOOT_FIRMWARE_BIOS, BOOT_FIRMWARE_UEFI32, BOOT_FIRMWARE_UEFI64 };
enum { BOOT_FRAMEBUFFER_RGB=1 };
struct boot_framebuffer {
    void *address; uint64_t width,height,pitch; uint16_t bpp;
    uint8_t memory_model,red_mask_size,red_mask_shift,green_mask_size,green_mask_shift,blue_mask_size,blue_mask_shift;
};
struct boot_video { uint64_t count; const struct boot_framebuffer *items; bool truncated; };
struct boot_module { const void *address; uint64_t size; const char *name,*path; bool invalid; };
struct boot_modules { uint64_t count; const struct boot_module *items; bool truncated; };
struct boot_firmware {
    enum boot_firmware_kind kind;
    uint64_t acpi_rsdp; /* Physical address, zero when absent/unusable. */
    const void *device_tree; /* Borrowed opaque blob, no DT parsing or port yet. */
    size_t device_tree_bytes; /* Zero until a backend validates the blob. */
};
struct boot_info {
    const char *protocol_name,*loader_name,*loader_version,*command_line;
    struct boot_memory_map memory;
    struct boot_video video;
    struct boot_modules modules;
    struct boot_firmware firmware;
    uint64_t direct_map_offset,kernel_physical,kernel_virtual;
    bool direct_map_available,kernel_address_available;
};
/* Metadata is a kernel-owned snapshot. Payload/framebuffer/DT bytes remain
 * borrowed and reserved. Install once before using boot_option. */
bool boot_info_install(const struct boot_info *);
const struct boot_info *boot_get_info(void);
bool boot_has_option(const struct boot_info *,const char *option);
bool boot_option(const char *option);
const char *boot_firmware_name(enum boot_firmware_kind);
const struct boot_info *boot_prepare(void); /* Selected boot backend. */
#endif
