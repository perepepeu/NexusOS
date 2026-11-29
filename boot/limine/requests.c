#include <boot/context.h>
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

bool boot_option(const char *option) {
    if (!command_line.response || !command_line.response->cmdline) return false;
    const char *text = command_line.response->cmdline;
    while (*text) {
        while (*text == ' ' || *text == '\t') ++text;
        const char *start = text;
        while (*text && *text != ' ' && *text != '\t') ++text;
        const char *expected = option;
        while (start < text && *expected && *start == *expected) { ++start; ++expected; }
        if (start == text && !*expected) return true;
    }
    return false;
}


void boot_prepare(struct boot_context *out) {
    /* Injecoes controladas de falhas do protocolo, apenas por cmdline de teste. */
    if (boot_option("selftest=boot-bad-revision")) base_revision[2] = 1;
    if (boot_option("selftest=boot-no-framebuffer")) framebuffer.response = 0;
    if (boot_option("selftest=boot-no-info")) bootloader_info.response = 0;
    if (boot_option("selftest=boot-no-hhdm")) hhdm.response = 0;
    if (boot_option("selftest=boot-no-address")) executable_address.response = 0;
    if (boot_option("selftest=boot-no-memory")) memory_map.response = 0;
    if (boot_option("selftest=boot-no-rsdp")) rsdp.response = 0;
    if (boot_option("selftest=boot-no-modules")) modules.response = 0;
    if (boot_option("selftest=boot-no-cmdline")) command_line.response = 0;

    if (!LIMINE_BASE_REVISION_SUPPORTED(base_revision)) {
        PANIC(ERR_BOOT_PROTOCOL, "Revisao do protocolo Limine nao suportada.");
    }
    out->framebuffer = framebuffer.response;
    out->bootloader_info = bootloader_info.response;
    out->hhdm = hhdm.response;
    out->executable_address = executable_address.response;
    out->rsdp = rsdp.response;
    out->memory_map = memory_map.response;
    out->modules = modules.response;
}
