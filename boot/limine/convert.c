#include <boot/limine_adapter.h>
static enum memory_class category(uint64_t type) {
    switch(type) {
    case LIMINE_MEMMAP_USABLE:return MEMORY_USABLE;
    case LIMINE_MEMMAP_BOOTLOADER_RECLAIMABLE:return MEMORY_BOOTLOADER;
    case LIMINE_MEMMAP_ACPI_RECLAIMABLE:return MEMORY_ACPI;
    case LIMINE_MEMMAP_ACPI_NVS:return MEMORY_NVS;
    case LIMINE_MEMMAP_EXECUTABLE_AND_MODULES:return MEMORY_KERNEL;
    case LIMINE_MEMMAP_RESERVED:case LIMINE_MEMMAP_RESERVED_MAPPED:return MEMORY_RESERVED;
    case LIMINE_MEMMAP_BAD_MEMORY:return MEMORY_BAD;
    case LIMINE_MEMMAP_FRAMEBUFFER:return MEMORY_FRAMEBUFFER;
    default:return MEMORY_UNKNOWN;
    }
}
void boot_limine_memory_convert(const struct limine_memmap_response *map,struct memory_region *storage,struct boot_memory_map *out) {
    if(!out)return;
    *out=(struct boot_memory_map){0}; if(!map)return;
    out->count=map->entry_count; out->regions=map->entries ? storage:NULL;
    if(!out->regions || out->count>MEMORY_MAX_REGIONS)return;
    for(uint64_t i=0;i<out->count;++i) {
        const struct limine_memmap_entry *entry=map->entries[i];
        storage[i]=entry ? (struct memory_region){.base=entry->base,.length=entry->length,
            .category=category(entry->type),.source_type=entry->type,
            .attributes=entry->type==LIMINE_MEMMAP_RESERVED_MAPPED ? MEMORY_REGION_FIRMWARE_MAPPED:0}:
            (struct memory_region){.category=MEMORY_UNKNOWN};
    }
}
static bool text_copy(const char *source,char *target,size_t capacity,const char **out) {
    *out=NULL; if(!source)return true;
    for(size_t i=0;i<capacity;++i) { target[i]=source[i]; if(!source[i]) { *out=target;return true; } }
    return false;
}
bool boot_limine_convert(const struct boot_limine_responses *raw,struct boot_snapshot *out) {
    if(!out)return false;
    *out=(struct boot_snapshot){0}; if(!raw)return false;
    struct boot_info *info=&out->info; info->protocol_name="Limine";
    if(raw->loader && (!text_copy(raw->loader->name,out->loader_name,sizeof out->loader_name,&info->loader_name) ||
        !text_copy(raw->loader->version,out->loader_version,sizeof out->loader_version,&info->loader_version)))goto invalid;
    if(!text_copy(raw->command_line ? raw->command_line->cmdline:"",out->command_line,sizeof out->command_line,&info->command_line))goto invalid;
    if(raw->hhdm) { info->direct_map_available=true;info->direct_map_offset=raw->hhdm->offset; }
    if(raw->kernel) { info->kernel_address_available=true;info->kernel_physical=raw->kernel->physical_base;info->kernel_virtual=raw->kernel->virtual_base; }
    boot_limine_memory_convert(raw->memory,out->regions,&info->memory);
    if(raw->video && raw->video->framebuffers) {
        info->video.count=raw->video->framebuffer_count<BOOT_MAX_FRAMEBUFFERS ? raw->video->framebuffer_count:BOOT_MAX_FRAMEBUFFERS;
        info->video.items=out->frames;info->video.truncated=raw->video->framebuffer_count>BOOT_MAX_FRAMEBUFFERS;
        for(uint64_t i=0;i<info->video.count;++i) {
            const struct limine_framebuffer *f=raw->video->framebuffers[i];if(!f)continue;
            out->frames[i]=(struct boot_framebuffer){.address=f->address,.width=f->width,.height=f->height,.pitch=f->pitch,.bpp=f->bpp,
                .memory_model=f->memory_model==LIMINE_FRAMEBUFFER_RGB ? BOOT_FRAMEBUFFER_RGB:0,
                .red_mask_size=f->red_mask_size,.red_mask_shift=f->red_mask_shift,.green_mask_size=f->green_mask_size,
                .green_mask_shift=f->green_mask_shift,.blue_mask_size=f->blue_mask_size,.blue_mask_shift=f->blue_mask_shift};
        }
    }
    if(raw->modules) {
        info->modules.count=raw->modules->module_count<BOOT_MAX_MODULES ? raw->modules->module_count:BOOT_MAX_MODULES;
        info->modules.truncated=raw->modules->module_count>BOOT_MAX_MODULES;
        if(raw->modules->modules) {
            info->modules.items=out->modules;
            for(uint64_t i=0;i<info->modules.count && i<BOOT_MAX_MODULES;++i) {
                const struct limine_file *f=raw->modules->modules[i];struct boot_module *m=&out->modules[i];
                if(!f) { m->invalid=true;continue; }
                m->address=f->address;m->size=f->size;
                bool name_ok=text_copy(f->string,out->names[i],BOOT_TEXT_MAX,&m->name);
                bool path_ok=text_copy(f->path,out->paths[i],BOOT_TEXT_MAX,&m->path);
                m->invalid=!name_ok || (!path_ok && (!m->name || !m->name[0]));
            }
        }
    }
    if(raw->firmware) switch(raw->firmware->firmware_type) {
    case LIMINE_FIRMWARE_TYPE_X86BIOS:info->firmware.kind=BOOT_FIRMWARE_BIOS;break;
    case LIMINE_FIRMWARE_TYPE_EFI32:info->firmware.kind=BOOT_FIRMWARE_UEFI32;break;
    case LIMINE_FIRMWARE_TYPE_EFI64:info->firmware.kind=BOOT_FIRMWARE_UEFI64;break;
    default:break;
    }
    if(raw->rsdp && raw->rsdp->address && info->direct_map_available && (uintptr_t)raw->rsdp->address>=info->direct_map_offset)
        info->firmware.acpi_rsdp=(uintptr_t)raw->rsdp->address-info->direct_map_offset;
    if(raw->device_tree)info->firmware.device_tree=raw->device_tree->dtb_ptr;
    return true;
invalid:
    info[0]=(struct boot_info){0};return false;
}
