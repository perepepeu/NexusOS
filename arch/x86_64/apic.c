#include <arch/cpu.h>
#include <arch/interrupts.h>
#include <io.h>
#include <panic.h>
#include <log.h>
#include <hal/mmio.h>
static uint64_t apic_pdpt[512] __attribute__((aligned(4096)));
static uint64_t apic_pd[512] __attribute__((aligned(4096)));
static uint64_t apic_pt[512] __attribute__((aligned(4096)));
void x86_apic_route_init(uint64_t hhdm, uint64_t physical, uint64_t virtual) {
    /* PIC em virtual wire: o LAPIC encaminha ExtINT; as IRQs continuam no PIC. */
    if (hal_cpu_get_info()->capabilities & HAL_CPU_APIC) {
        uint64_t base = x86_read_msr(0x1b);
        if (base & (1u << 10)) {
            x86_write_msr(0x808, 0);
            x86_write_msr(0x80f, 0x1ff);
            x86_write_msr(0x835, 0x700);
            x86_write_msr(0x836, 0x400);
        } else {
            KASSERT(base & (1u << 11));
            uintptr_t cr3, cr4;
            cr3 = x86_read_cr3();
            cr4 = x86_read_cr4();
            KASSERT(!(cr4 & (1u << 12))); /* Esta pagina usa tabelas de 4 niveis. */
            uint64_t *pml4 = (uint64_t *)(hhdm + (cr3 & 0x000ffffffffff000ull));
            const uintptr_t mmio = 0xfffffe0000000000ull;
            unsigned int slot = (mmio >> 39) & 511;
            KASSERT(pml4[slot] == 0);
            apic_pt[0] = (base & 0x000ffffffffff000ull) | 0x1b; /* RW, PCD, PWT. */
            apic_pd[0] = ((uintptr_t)apic_pt - virtual + physical) | 3;
            apic_pdpt[0] = ((uintptr_t)apic_pd - virtual + physical) | 3;
            pml4[slot] = ((uintptr_t)apic_pdpt - virtual + physical) | 3;
            x86_invalidate_page(mmio);
            const struct hal_mmio_region lapic={(void *)mmio,4096};
            KASSERT(hal_mmio_write32(&lapic,0x80,0)==HAL_DEVICE_OK);
            KASSERT(hal_mmio_write32(&lapic,0xf0,0x1ff)==HAL_DEVICE_OK);
            KASSERT(hal_mmio_write32(&lapic,0x350,0x700)==HAL_DEVICE_OK);
            KASSERT(hal_mmio_write32(&lapic,0x360,0x400)==HAL_DEVICE_OK);
        }
        outb(0x22, 0x70); outb(0x23, 1);
        log_info("irq", "LAPIC: ExtINT virtual wire para o PIC.");
    } else {
        outb(0x22, 0x70); outb(0x23, 0);
    }
}
