#include <boot_info.h>
static const struct boot_info *current;
bool boot_info_install(const struct boot_info *info) { if (!info || current) return false; current=info; return true; }
const struct boot_info *boot_get_info(void) { return current; }
bool boot_has_option(const struct boot_info *info,const char *option) {
    if (!info || !info->command_line || !option || !*option) return false;
    const char *text=info->command_line; size_t length=0;
    while (length<BOOT_CMDLINE_MAX && text[length]) ++length;
    if (length==BOOT_CMDLINE_MAX) return false;
    const char *end=text+length;
    while (text<end) {
        while (text<end && (*text==' ' || *text=='\t')) ++text;
        const char *start=text;
        while (text<end && *text!=' ' && *text!='\t') ++text;
        const char *expected=option;
        while (start<text && *expected && *start==*expected) { ++start; ++expected; }
        if (start==text && !*expected) return true;
    }
    return false;
}
bool boot_option(const char *option) { return boot_has_option(current,option); }
const char *boot_firmware_name(enum boot_firmware_kind kind) {
    switch(kind) {
    case BOOT_FIRMWARE_BIOS:return "BIOS";
    case BOOT_FIRMWARE_UEFI32:return "UEFI32";
    case BOOT_FIRMWARE_UEFI64:return "UEFI64";
    default:return "desconhecido";
    }
}
