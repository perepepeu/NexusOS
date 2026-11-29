#ifndef NEXUS_MEMORY_H
#define NEXUS_MEMORY_H
#include <stdbool.h>
#include <stdint.h>
#include <hal/page.h>

enum { MEMORY_MAX_REGIONS = 1024, MEMORY_PAGE_SIZE = HAL_PAGE_SIZE };
enum memory_class {
    MEMORY_USABLE, MEMORY_BOOTLOADER, MEMORY_ACPI, MEMORY_NVS, MEMORY_KERNEL,
    MEMORY_RESERVED, MEMORY_BAD, MEMORY_FRAMEBUFFER, MEMORY_UNKNOWN, MEMORY_CLASS_COUNT
};
enum { MEMORY_REGION_FIRMWARE_MAPPED=1 };
/* source_type is diagnostic data; policy uses category/attributes only. */
struct memory_region { uint64_t base, length; enum memory_class category; uint64_t source_type; unsigned int attributes; };
struct boot_memory_map { uint64_t count; const struct memory_region *regions; };
bool memory_region_at(unsigned int index, struct memory_region *out);

enum memory_error {
    MEMORY_OK, MEMORY_MISSING, MEMORY_TOO_MANY, MEMORY_BAD_ENTRY,
    MEMORY_UNSORTED, MEMORY_OVERLAP, MEMORY_OVERFLOW
};
struct memory_stats {
    uint64_t bytes[MEMORY_CLASS_COUNT];
    uint64_t ram_bytes; /* Uniao das regioes identificadas como RAM; exclui reservada/MMIO. */
    uint64_t usable_pages, largest_base, largest_bytes, highest_address;
    unsigned int region_count;
    bool valid;
};

const struct memory_stats *memory_get_stats(void);
enum memory_error memory_detect(const struct boot_memory_map *);
const struct memory_region *memory_get_region(unsigned int index);
const char *memory_type_name(const struct memory_region *);
const char *memory_error_name(enum memory_error error);
bool memory_test_run(void);
#endif
