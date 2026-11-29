#include <boot/limine_adapter.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static struct boot_snapshot snapshot;
int main(void) {
    char loader[]="Limine",version[]="test",cmd[]="  log=debug\tselftest=pmm mode=x  ",name[]="alpha",path[]="boot():/alpha.elf";
    unsigned char data[16]={0};
    struct limine_bootloader_info_response info={.name=loader,.version=version};
    struct limine_executable_cmdline_response command={.cmdline=cmd};
    struct limine_hhdm_response hhdm={.offset=0xffff800000000000ull};
    struct limine_executable_address_response kernel={.physical_base=0x100000,.virtual_base=0xffffffff80000000ull};
    struct limine_memmap_entry region={0x1000,0x4000,LIMINE_MEMMAP_USABLE};
    struct limine_memmap_entry *regions[]={&region};
    struct limine_memmap_response memory={.entry_count=1,.entries=regions};
    struct limine_file file={.address=data,.size=sizeof data,.string=name,.path=path};
    struct limine_file *files[BOOT_MAX_MODULES];for(size_t i=0;i<BOOT_MAX_MODULES;++i)files[i]=&file;
    struct limine_module_response modules={.module_count=1,.modules=files};
    struct limine_framebuffer frame={.address=data,.width=800,.height=600,.pitch=3200,.bpp=32,.memory_model=LIMINE_FRAMEBUFFER_RGB,
        .red_mask_size=8,.red_mask_shift=16,.green_mask_size=8,.green_mask_shift=8,.blue_mask_size=8};
    struct limine_framebuffer *frames[BOOT_MAX_FRAMEBUFFERS];for(size_t i=0;i<BOOT_MAX_FRAMEBUFFERS;++i)frames[i]=&frame;
    struct limine_framebuffer_response video={.framebuffer_count=1,.framebuffers=frames};
    struct limine_firmware_type_response firmware={.firmware_type=LIMINE_FIRMWARE_TYPE_EFI64};
    struct limine_rsdp_response rsdp={.address=(void *)(uintptr_t)(hhdm.offset+0x1234)};
    struct limine_dtb_response dtb={.dtb_ptr=data};
    struct boot_limine_responses raw={&info,&command,&hhdm,&kernel,&memory,&video,&modules,&firmware,&rsdp,&dtb};
    assert(boot_limine_convert(&raw,&snapshot));
    const struct boot_info *b=&snapshot.info;
    assert(b->direct_map_available && b->direct_map_offset==hhdm.offset && b->kernel_address_available && b->kernel_physical==0x100000);
    assert(b->firmware.kind==BOOT_FIRMWARE_UEFI64 && b->firmware.acpi_rsdp==0x1234 && b->firmware.device_tree==data && !b->firmware.device_tree_bytes);
    assert(b->video.count==1 && b->video.items[0].memory_model==BOOT_FRAMEBUFFER_RGB && b->video.items[0].pitch==3200);
    assert(b->modules.count==1 && b->modules.items[0].address==data && !strcmp(b->modules.items[0].name,"alpha"));
    assert(memory_detect(&b->memory)==MEMORY_OK && memory_get_stats()->usable_pages==4);
    assert(boot_has_option(b,"log=debug") && boot_has_option(b,"selftest=pmm") && boot_has_option(b,"mode=x"));
    assert(!boot_has_option(b,"log") && !boot_has_option(b,"debug") && !boot_has_option(b,"mode=xy") && !boot_has_option(b,""));
    loader[0]='X';version[0]='X';cmd[2]='X';name[0]='X';path[0]='X';region.length=1;frame.width=1;file.size=1;
    assert(!strcmp(b->loader_name,"Limine") && !strcmp(b->loader_version,"test") && boot_has_option(b,"log=debug"));
    assert(!strcmp(b->modules.items[0].name,"alpha") && b->modules.items[0].size==16 && b->video.items[0].width==800 && b->memory.regions[0].length==0x4000);
    modules.module_count=BOOT_MAX_MODULES+100;video.framebuffer_count=BOOT_MAX_FRAMEBUFFERS+100;
    assert(boot_limine_convert(&raw,&snapshot) && b->modules.count==BOOT_MAX_MODULES && b->modules.truncated && b->video.count==BOOT_MAX_FRAMEBUFFERS && b->video.truncated);
    files[0]=NULL;assert(boot_limine_convert(&raw,&snapshot) && b->modules.items[0].invalid);files[0]=&file;
    region.type=LIMINE_MEMMAP_RESERVED_MAPPED;assert(boot_limine_convert(&raw,&snapshot));
    assert(b->memory.regions[0].category==MEMORY_RESERVED && (b->memory.regions[0].attributes & MEMORY_REGION_FIRMWARE_MAPPED));
    firmware.firmware_type=LIMINE_FIRMWARE_TYPE_X86BIOS;assert(boot_limine_convert(&raw,&snapshot) && b->firmware.kind==BOOT_FIRMWARE_BIOS);
    firmware.firmware_type=LIMINE_FIRMWARE_TYPE_EFI32;assert(boot_limine_convert(&raw,&snapshot) && b->firmware.kind==BOOT_FIRMWARE_UEFI32);
    firmware.firmware_type=999;rsdp.address=(void *)1;assert(boot_limine_convert(&raw,&snapshot) && b->firmware.kind==BOOT_FIRMWARE_UNKNOWN && !b->firmware.acpi_rsdp);
    memory.entry_count=MEMORY_MAX_REGIONS+1;assert(boot_limine_convert(&raw,&snapshot) && memory_detect(&b->memory)==MEMORY_TOO_MANY);
    memory.entry_count=1;regions[0]=NULL;assert(boot_limine_convert(&raw,&snapshot) && memory_detect(&b->memory)==MEMORY_BAD_ENTRY);
    char long_text[BOOT_CMDLINE_MAX];memset(long_text,'x',sizeof long_text);command.cmdline=long_text;
    assert(!boot_limine_convert(&raw,&snapshot) && !b->command_line);
    struct boot_info invalid={.command_line=long_text};assert(!boot_has_option(&invalid,"x"));
    command.cmdline="";file.string=long_text;assert(boot_limine_convert(&raw,&snapshot) && b->modules.items[0].invalid);
    struct boot_limine_responses missing={0};assert(boot_limine_convert(&missing,&snapshot));
    assert(!b->loader_name && !b->video.count && !b->modules.items && !b->firmware.acpi_rsdp && !boot_has_option(b,"log=debug"));
    assert(memory_detect(&b->memory)==MEMORY_MISSING);
    assert(!boot_limine_convert(NULL,&snapshot) && !boot_limine_convert(&raw,NULL));
    assert(boot_info_install(b) && boot_get_info()==b && !boot_info_install(b) && !boot_option(NULL));
    puts("OK: BootInfo snapshot, limites, firmware, DT opaco, ausencia, mapas e tokens sem dependencia do protocolo.");
}
