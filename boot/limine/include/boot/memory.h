#ifndef NEXUS_BOOT_MEMORY_H
#define NEXUS_BOOT_MEMORY_H
#include <memory.h>
#include <boot/limine.h>
/* Legacy Limine adapter; physical allocation consumes memory_region_at only. */
enum memory_error memory_detect(const struct limine_memmap_response *map);
const struct limine_memmap_entry *memory_get_region(unsigned int index);
const char *memory_type_name(uint64_t type);
#endif
