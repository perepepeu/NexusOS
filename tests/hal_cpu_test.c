#include <arch/cpu.h>
#include <hal/spinlock.h>
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

static _Thread_local bool irq_enabled = true;
uint64_t irq_save(void) { bool saved = irq_enabled; irq_enabled = false; return saved ? 1u << 9 : 0; }
void irq_restore(uint64_t saved) { if (saved & (1u << 9)) irq_enabled = true; }
bool hal_interrupts_enabled(void) { return irq_enabled; }

static unsigned int fixture;
static struct x86_cpuid_result query(uint32_t leaf, uint32_t subleaf) {
    assert(subleaf == 0);
    switch (leaf) {
    case 0: return (struct x86_cpuid_result){fixture ? 1:0, 0x756e6547, 0x6c65746e, 0x49656e69};
    case 1:
        assert(fixture);
        return (struct x86_cpuid_result){.a = fixture == 3 ? 0x00240f31:0x000306a9,
            .c = (1u << 21) | (1u << 26),
            .d = 1 | (1u << 4) | (1u << 5) | (1u << 9) | (1u << 11) | (1u << 26)};
    case 0x80000000u: return (struct x86_cpuid_result){.a = fixture ? 0x80000008u:0x80000000u};
    case 0x80000001u:
        assert(fixture); return (struct x86_cpuid_result){.d = (1u << 20) | (1u << 29)};
    case 0x80000008u:
        assert(fixture); return (struct x86_cpuid_result){.a = fixture == 2 ? 0xffffffffu:(57u << 8) | 48u};
    default: assert(!"unexpected CPUID leaf"); return (struct x86_cpuid_result){0};
    }
}
static void identity(void) {
    struct hal_cpu_info cpu;
    fixture = 0; x86_cpu_describe(&cpu, query);
    assert(strcmp(cpu.vendor, "GenuineIntel") == 0 && cpu.capabilities == 0);
    assert(cpu.physical_address_bits == 36 && cpu.virtual_address_bits == 48);
    fixture = 1; x86_cpu_describe(&cpu, query);
    assert(cpu.family == 6 && cpu.model == 58 && cpu.stepping == 9);
    assert(cpu.capabilities == 1023 && cpu.physical_address_bits == 48 && cpu.virtual_address_bits == 57);
    fixture = 2; x86_cpu_describe(&cpu, query);
    assert(cpu.physical_address_bits == 36 && cpu.virtual_address_bits == 48);
    fixture = 3; x86_cpu_describe(&cpu, query);
    assert(cpu.family == 17 && cpu.model == 67 && cpu.stepping == 1);
    hal_cpu_query(&cpu);
    assert(cpu.architecture == HAL_ARCH_X86_64 && cpu.word_bits == 64 && cpu.vendor[0] && cpu.vendor[12] == 0);
    assert(cpu.little_endian && !strcmp(cpu.architecture_name, "x86_64"));
    assert(hal_cpu_get_info() == NULL); /* Host never executes privileged init. */
    assert(hal_cpu_online_count() == 1 && hal_cpu_current_id() == HAL_BOOT_CPU_ID);
    assert(sizeof(hal_phys_addr_t) == 8 && sizeof(hal_virt_addr_t) == sizeof(void *));
}
static hal_atomic_u32 count32 = HAL_ATOMIC_INIT(0);
static hal_atomic_u64 count64 = HAL_ATOMIC_INIT(0);
static hal_spinlock lock = HAL_SPINLOCK_INIT;
static uint64_t protected_count;
static void *worker(void *argument) {
    (void)argument;
    for (unsigned int i = 0; i < 10000; ++i) {
        hal_atomic_u32_fetch_add(&count32, 1);
        hal_atomic_u64_fetch_add(&count64, 1);
        hal_spin_lock(&lock); ++protected_count; hal_spin_unlock(&lock);
    }
    return NULL;
}
static hal_atomic_u32 message_ready = HAL_ATOMIC_INIT(0);
static unsigned int message;
static void *producer(void *argument) {
    (void)argument;
    for (unsigned int i = 1; i <= 10000; ++i) {
        while (hal_atomic_u32_load(&message_ready)) hal_cpu_relax();
        message = i;
        hal_atomic_u32_store(&message_ready, 1);
    }
    return NULL;
}
static void *consumer(void *argument) {
    (void)argument;
    for (unsigned int i = 1; i <= 10000; ++i) {
        while (!hal_atomic_u32_load(&message_ready)) hal_cpu_relax();
        assert(message == i);
        hal_atomic_u32_store(&message_ready, 0);
    }
    return NULL;
}
static void synchronization(void) {
    hal_atomic_u32 a = HAL_ATOMIC_INIT(UINT32_MAX);
    hal_atomic_u64 b = HAL_ATOMIC_INIT(UINT64_MAX);
    assert(hal_atomic_u32_fetch_add(&a, 1) == UINT32_MAX && hal_atomic_u32_load(&a) == 0);
    assert(hal_atomic_u64_fetch_add(&b, 1) == UINT64_MAX && hal_atomic_u64_load(&b) == 0);
    assert(hal_atomic_u32_exchange(&a, 3) == 0 && hal_atomic_u32_load(&a) == 3);
    assert(hal_atomic_u64_exchange(&b, 5) == 0 && hal_atomic_u64_load(&b) == 5);
    uint32_t e32 = 2; uint64_t e64 = 4;
    assert(!hal_atomic_u32_compare_exchange(&a, &e32, 8) && e32 == 3);
    assert(!hal_atomic_u64_compare_exchange(&b, &e64, 9) && e64 == 5);
    assert(hal_atomic_u32_compare_exchange(&a, &e32, 8));
    assert(hal_atomic_u64_compare_exchange(&b, &e64, 9));
    pthread_t threads[4];
    for (unsigned int i = 0; i < 4; ++i) assert(!pthread_create(&threads[i], NULL, worker, NULL));
    for (unsigned int i = 0; i < 4; ++i) assert(!pthread_join(threads[i], NULL));
    assert(hal_atomic_u32_load(&count32) == 40000 && hal_atomic_u64_load(&count64) == 40000);
    assert(protected_count == 40000);
    assert(!pthread_create(&threads[0], NULL, producer, NULL));
    assert(!pthread_create(&threads[1], NULL, consumer, NULL));
    assert(!pthread_join(threads[0], NULL) && !pthread_join(threads[1], NULL));
    assert(hal_spin_trylock(&lock) && !hal_spin_trylock(&lock)); hal_spin_unlock(&lock);
    uint64_t outer = irq_save(), inner = hal_spin_lock_irqsave(&lock);
    assert(!irq_enabled); hal_spin_unlock_irqrestore(&lock, inner); assert(!irq_enabled);
    irq_restore(outer); assert(irq_enabled);
    outer = hal_spin_lock_irqsave(&lock); assert(!irq_enabled);
    hal_spin_unlock_irqrestore(&lock, outer); assert(irq_enabled);
    hal_compiler_barrier(); hal_read_barrier(); hal_write_barrier(); hal_memory_barrier();
}
int main(void) {
    identity(); synchronization();
    puts("OK: HAL CPU, synthetic/real CPUID, address types, atomic wrap/CAS, contention, publication and nested IRQ locks.");
}
