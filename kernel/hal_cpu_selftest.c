#include <hal/cpu.h>
#include <hal/spinlock.h>
#include <panic.h>
#include <log.h>

void hal_cpu_selftest(void) {
    const struct hal_cpu_info *cpu = hal_cpu_get_info();
    KASSERT(cpu && cpu->architecture == HAL_ARCH_X86_64 && cpu->word_bits == 64);
    KASSERT(cpu->vendor[0] && cpu->vendor[12] == 0 && cpu->little_endian);
    KASSERT(cpu->capabilities & HAL_CPU_LONG_MODE);
    KASSERT(hal_cpu_online_count() == 1 && hal_cpu_current_id() == HAL_BOOT_CPU_ID);
    KASSERT(hal_cpu_init()); /* Idempotent; must not reapply policy. */
    hal_atomic_u64 counter = HAL_ATOMIC_INIT(0);
    KASSERT(hal_atomic_u64_fetch_add(&counter, 7) == 0);
    uint64_t expected = 7;
    KASSERT(hal_atomic_u64_compare_exchange(&counter, &expected, 9));
    expected = 7;
    KASSERT(!hal_atomic_u64_compare_exchange(&counter, &expected, 11) && expected == 9);
    hal_spinlock lock = HAL_SPINLOCK_INIT;
    bool enabled = hal_interrupts_enabled();
    uint64_t outer = irq_save();
    uint64_t inner = hal_spin_lock_irqsave(&lock);
    KASSERT(!hal_interrupts_enabled() && !hal_spin_trylock(&lock));
    hal_memory_barrier();
    hal_spin_unlock_irqrestore(&lock, inner);
    KASSERT(!hal_interrupts_enabled());
    irq_restore(outer);
    KASSERT(hal_interrupts_enabled() == enabled);
    outer = hal_spin_lock_irqsave(&lock);
    KASSERT(!hal_interrupts_enabled());
    hal_spin_unlock_irqrestore(&lock, outer);
    KASSERT(hal_interrupts_enabled() == enabled && hal_atomic_u64_load(&counter) == 9);
    log_info("test", "HAL CPU: identidade, atomicos, spinlocks e estado IRQ: OK.");
}
