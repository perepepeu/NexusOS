#include <arch/interrupts.h>
#include <stddef.h>
#include <io.h>
#include <log.h>
#include <panic.h>
struct descriptor_pointer { uint16_t limit; uint64_t base; } __attribute__((packed));
struct tss64 {
    uint32_t reserved0;
    uint64_t rsp[3], reserved1, ist[7], reserved2;
    uint16_t reserved3, iomap;
} __attribute__((packed));
struct idt_gate {
    uint16_t low, selector;
    uint8_t ist, attributes;
    uint16_t middle;
    uint32_t high, reserved;
} __attribute__((packed));
_Static_assert(sizeof(struct tss64) == 104, "Tamanho do TSS");
_Static_assert(sizeof(struct idt_gate) == 16, "Tamanho do gate IDT");
_Static_assert(offsetof(struct interrupt_frame, vector) == 120, "ABI Assembly/C");
_Static_assert(offsetof(struct interrupt_frame, cs) == 144, "ABI retorno Ring 3");

static uint64_t gdt[7] __attribute__((aligned(16)));
static struct tss64 tss;
static struct idt_gate idt[256] __attribute__((aligned(16)));
static uint8_t privilege_stack[16384] __attribute__((aligned(16)));
static uint8_t double_fault_stack[16384] __attribute__((aligned(16)));
static uint8_t nmi_stack[16384] __attribute__((aligned(16)));
extern void *isr_table[256];
extern void gdt_load(const struct descriptor_pointer *pointer);

static void gdt_init(void) {
    gdt[1] = 0x00af9a000000ffff; /* Ring 0: codigo 64 bits. */
    gdt[2] = 0x00cf92000000ffff; /* Ring 0: dados. */
    gdt[5] = 0x00affa000000ffff; /* Ring 3: codigo 64 bits (0x2b). */
    gdt[6] = 0x00cff2000000ffff; /* Ring 3: dados (0x33). */
    tss.rsp[0] = (uintptr_t)(privilege_stack + sizeof privilege_stack);
    tss.ist[0] = (uintptr_t)(double_fault_stack + sizeof double_fault_stack);
    tss.ist[1] = (uintptr_t)(nmi_stack + sizeof nmi_stack);
    tss.iomap = sizeof tss; /* Sem permissao de I/O em ring 3. */
    uint64_t base = (uintptr_t)&tss;
    uint64_t limit = sizeof tss - 1;
    gdt[3] = (limit & 0xffff) | ((base & 0xffffff) << 16)
        | (0x89ull << 40) | (((limit >> 16) & 15) << 48) | (((base >> 24) & 255) << 56);
    gdt[4] = base >> 32;
    struct descriptor_pointer pointer = {sizeof gdt - 1, (uintptr_t)gdt};
    gdt_load(&pointer);
    log_info("gdt", "GDT e TSS carregadas. CS=0x08 DS=0x10 TR=0x18.");
    log_info("gdt", "Segmentos Ring 3 prontos: CS=0x2b SS=0x33; bitmap de I/O negado.");
}

static void idt_init(void) {
    for (unsigned int i = 0; i < 256; ++i) {
        uint64_t address = (uintptr_t)isr_table[i];
        idt[i] = (struct idt_gate){
            .low = address, .selector = 0x08,
            .ist = i == 8 ? 1 : i == 2 ? 2 : 0,
            .attributes = i == 0x80 ? 0xee : 0x8e, .middle = address >> 16, .high = address >> 32,
        };
    }
    struct descriptor_pointer pointer = {sizeof idt - 1, (uintptr_t)idt};
    __asm__ volatile ("lidt %0" : : "m"(pointer) : "memory");
    log_info("idt", "IDT carregada: 256 vetores. IST para double fault e NMI.");
}


void x86_tables_init(void) { gdt_init(); idt_init(); }
void x86_set_kernel_stack(uint64_t top) {
    uint64_t flags = irq_save();
    KASSERT(!top || ((top >> 48) == 0xffff && !(top & 15)));
    tss.rsp[0] = top ? top : (uintptr_t)(privilege_stack + sizeof privilege_stack);
    irq_restore(flags);
}
uint64_t x86_kernel_stack(void) { return tss.rsp[0]; }


void x86_tables_selftest(void) {
    struct descriptor_pointer gdtr, idtr;
    uint16_t cs, ds, tr;
    __asm__ volatile ("sgdt %0" : "=m"(gdtr));
    __asm__ volatile ("sidt %0" : "=m"(idtr));
    __asm__ volatile ("mov %%cs, %0" : "=r"(cs));
    __asm__ volatile ("mov %%ds, %0" : "=r"(ds));
    __asm__ volatile ("str %0" : "=r"(tr));
    KASSERT(gdtr.base == (uintptr_t)gdt && gdtr.limit == sizeof gdt - 1);
    KASSERT(idtr.base == (uintptr_t)idt && idtr.limit == sizeof idt - 1);
    KASSERT(cs == 8 && ds == 16 && tr == 24);
    KASSERT(((gdt[5] >> 40) & 255) == 0xfa && ((gdt[6] >> 40) & 255) == 0xf2);
    KASSERT((gdt[5] & (1ull << 53)) && !(gdt[5] & (1ull << 54)));
    KASSERT(tss.iomap == sizeof tss && tss.rsp[0] && !(tss.rsp[0] & 15));
}

bool x86_fault_stack_valid(uint64_t vector, const struct interrupt_frame *frame) {
    const uint8_t *stack = vector == 8 ? double_fault_stack : vector == 2 ? nmi_stack : NULL;
    if (!stack) return true;
    uintptr_t at = (uintptr_t)frame, base = (uintptr_t)stack;
    return at >= base && at - base <= sizeof double_fault_stack - sizeof *frame;
}
__attribute__((noreturn)) void x86_test_double_fault(void) {
    /* #GP com gate ausente provoca #NP durante a entrega, promovida a #DF. */
    hal_interrupt_disable();
    idt[13].attributes = 0;
    __asm__ volatile ("mov $0xfff8, %%ax; mov %%ax, %%ds" : : : "rax", "memory");
    PANIC(ERR_SELFTEST, "Double fault de teste nao foi gerado.");
}
