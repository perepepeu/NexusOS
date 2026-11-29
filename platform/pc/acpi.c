#include <platform/firmware.h>
#include <acpi_s5.h>
static uint32_t u32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static uint64_t u64(const uint8_t *p) { return u32(p) | (uint64_t)u32(p + 4) << 32; }
static bool signature(const uint8_t *p, const char *text, unsigned int size) {
    for (unsigned int i = 0; i < size; ++i) if (p[i] != (uint8_t)text[i]) return false;
    return true;
}
static bool checksum(const uint8_t *p, uint32_t size) {
    uint8_t sum = 0;
    for (uint32_t i = 0; i < size; ++i) sum += p[i];
    return sum == 0;
}

static const uint8_t *mapped(const struct platform_firmware_reader *reader,uint64_t address,size_t bytes) {
    return address && bytes && address<=UINT64_MAX-bytes ? reader->map(reader->context,address,bytes):NULL;
}
static const uint8_t *table(const struct platform_firmware_reader *reader,uint64_t physical, const char *expected) {
    const uint8_t *header = mapped(reader,physical, 36);
    if (!header || !signature(header, expected, 4)) return 0;
    uint32_t size = u32(header + 4);
    if (size < 36 || size > 1024 * 1024) return 0;
    const uint8_t *full = mapped(reader,physical, size);
    return full && checksum(full, size) ? full : 0;
}

static uint16_t gas_port(const uint8_t *gas, uint8_t width) {
    uint64_t address = u64(gas + 4);
    return gas[0] == 1 && gas[1] == width && gas[2] == 0 &&
        (gas[3] == 0 || gas[3] == (width == 8 ? 1 : 2)) && address && address <= 0xffff
        ? (uint16_t)address : 0;
}

bool platform_acpi_discover(const struct platform_firmware_reader *reader,struct platform_acpi_power *out) {
    if(!out)return false;
    *out=(struct platform_acpi_power){0};
    if(!reader || !reader->map)return false;
    const uint8_t *rsdp = mapped(reader,reader->rsdp, 20);
    if (!rsdp || !signature(rsdp, "RSD PTR ", 8) || !checksum(rsdp, 20)) goto unavailable;
    const uint8_t *root = 0;
    unsigned int entry_size = 4;
    if (rsdp[15] >= 2) {
        rsdp = mapped(reader,reader->rsdp, 36);
        if (!rsdp) goto unavailable;
        uint32_t size = u32(rsdp + 20);
        if (size < 36 || size > 4096 || !mapped(reader,reader->rsdp, size) ||
                !checksum(rsdp, size)) goto unavailable;
        root = table(reader,u64(rsdp + 24), "XSDT");
        if (root) entry_size = 8;
    }
    if (!root) root = table(reader,u32(rsdp + 16), "RSDT");
    if (!root || (u32(root + 4) - 36) % entry_size) goto unavailable;
    const uint8_t *fadt = 0;
    for (uint32_t i = 36; i < u32(root + 4); i += entry_size) {
        uint64_t address = entry_size == 8 ? u64(root + i) : u32(root + i);
        fadt = table(reader,address, "FACP");
        if (fadt) break;
    }
    if (!fadt || u32(fadt + 4) < 116) goto unavailable;
    uint32_t size = u32(fadt + 4), flags = u32(fadt + 112);
    if (size >= 129 && (flags & (1u << 10))) {
        out->reset_port = gas_port(fadt + 116, 8);
        out->reset_value = fadt[128];
    }
    if (flags & (1u << 20)) goto unavailable; /* HW-reduced requer outro backend. */
    uint32_t a = u32(fadt + 64), b = u32(fadt + 68), smi = u32(fadt + 48);
    if (fadt[89] >= 2) { if (a && a <= 0xffff) out->pm1a = a; if (b && b <= 0xffff) out->pm1b = b; }
    if (!out->pm1a && size >= 184) out->pm1a = gas_port(fadt + 172, 16);
    if (!out->pm1b && size >= 196) out->pm1b = gas_port(fadt + 184, 16);
    if (smi && smi <= 0xffff) out->smi_port = smi;
    out->acpi_enable = fadt[52];
    uint64_t dsdt_address = size >= 148 && u64(fadt + 140) ? u64(fadt + 140) : u32(fadt + 40);
    const uint8_t *dsdt = table(reader,dsdt_address, "DSDT");
    bool b_present = b || (size >= 196 && u64(fadt + 188));
    out->sleep_supported = out->pm1a && (!b_present || out->pm1b) && dsdt &&
        acpi_find_s5(dsdt + 36, u32(dsdt + 4) - 36, &out->sleep_a, &out->sleep_b);
    return true;
unavailable:
    return false;
}
