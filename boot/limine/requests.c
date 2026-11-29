#include <boot_info.h>
#include <boot/limine_adapter.h>
#include <panic.h>
__attribute__((used, section(".limine_requests_start")))
static volatile uint64_t requests_start[] = LIMINE_REQUESTS_START_MARKER;

__attribute__((used, section(".limine_requests")))
static volatile uint64_t base_revision[] = LIMINE_BASE_REVISION(6);

__attribute__((used, section(".limine_requests")))
static volatile struct limine_bootloader_info_request bootloader_info = {
    .id = LIMINE_BOOTLOADER_INFO_REQUEST_ID,
    .revision = 0,
};

__attribute__((used, section(".limine_requests")))
static volatile struct limine_framebuffer_request framebuffer = {
    .id = LIMINE_FRAMEBUFFER_REQUEST_ID,
    .revision = 0,
};

__attribute__((used, section(".limine_requests")))
static volatile struct limine_executable_cmdline_request command_line = {
    .id = LIMINE_EXECUTABLE_CMDLINE_REQUEST_ID,
    .revision = 0,
};

__attribute__((used, section(".limine_requests")))
static volatile struct limine_hhdm_request hhdm = {.id = LIMINE_HHDM_REQUEST_ID};
__attribute__((used, section(".limine_requests")))
static volatile struct limine_executable_address_request executable_address = {
    .id = LIMINE_EXECUTABLE_ADDRESS_REQUEST_ID,
};
__attribute__((used, section(".limine_requests")))
static volatile struct limine_rsdp_request rsdp = {.id = LIMINE_RSDP_REQUEST_ID};
__attribute__((used, section(".limine_requests")))
static volatile struct limine_memmap_request memory_map = {.id = LIMINE_MEMMAP_REQUEST_ID};
__attribute__((used, section(".limine_requests")))
static volatile struct limine_module_request modules = {.id = LIMINE_MODULE_REQUEST_ID};

__attribute__((used, section(".limine_requests_end")))
static volatile uint64_t requests_end[] = LIMINE_REQUESTS_END_MARKER;

__attribute__((used, section(".limine_requests")))
static volatile struct limine_firmware_type_request firmware = {.id=LIMINE_FIRMWARE_TYPE_REQUEST_ID};
__attribute__((used, section(".limine_requests")))
static volatile struct limine_dtb_request device_tree = {.id=LIMINE_DTB_REQUEST_ID};
static struct boot_snapshot snapshot;
static bool raw_option(const char *option) {
    struct boot_info info={.command_line=command_line.response ? command_line.response->cmdline:NULL};
    return boot_has_option(&info,option);
}
const struct boot_info *boot_prepare(void) {
    /* Injecoes controladas de falhas do protocolo, apenas por cmdline de teste. */
    if (raw_option("selftest=boot-bad-revision")) base_revision[2] = 1;
    if (raw_option("selftest=boot-no-framebuffer")) framebuffer.response = 0;
    if (raw_option("selftest=boot-no-info")) bootloader_info.response = 0;
    if (raw_option("selftest=boot-no-hhdm")) hhdm.response = 0;
    if (raw_option("selftest=boot-no-address")) executable_address.response = 0;
    if (raw_option("selftest=boot-no-memory")) memory_map.response = 0;
    if (raw_option("selftest=boot-no-rsdp")) rsdp.response = 0;
    if (raw_option("selftest=boot-no-modules")) modules.response = 0;
    if (raw_option("selftest=boot-no-cmdline")) command_line.response = 0;
    if (raw_option("selftest=boot-no-firmware")) firmware.response = 0;

    if (!LIMINE_BASE_REVISION_SUPPORTED(base_revision)) {
        PANIC(ERR_BOOT_PROTOCOL, "Revisao do protocolo Limine nao suportada.");
    }
    struct boot_limine_responses raw={.loader=bootloader_info.response,.command_line=command_line.response,
        .hhdm=hhdm.response,.kernel=executable_address.response,.memory=memory_map.response,
        .video=framebuffer.response,.modules=modules.response,.firmware=firmware.response,
        .rsdp=rsdp.response,.device_tree=device_tree.response};
    if(!boot_limine_convert(&raw,&snapshot))PANIC(ERR_BOOT_INFO,"Metadados de boot excedem os limites.");
    KASSERT(boot_info_install(&snapshot.info));return &snapshot.info;
}
