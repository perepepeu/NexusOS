#ifndef NEXUS_HAL_SPINLOCK_H
#define NEXUS_HAL_SPINLOCK_H
#include <hal/atomic.h>
#include <hal/cpu.h>
#include <hal/io.h>
typedef struct { hal_atomic_u32 held; } hal_spinlock;
#define HAL_SPINLOCK_INIT { .held = HAL_ATOMIC_INIT(0) }
/* Nonrecursive: never sleep/yield or acquire from NMI. Plain locks require
 * preemption disabled (or absent); use irqsave for task/IRQ-shared locks.
 * No lock here makes existing global kernel state SMP-safe. */
static inline bool hal_spin_trylock(hal_spinlock *lock) {
    uint32_t expected = 0;
    return hal_atomic_u32_compare_exchange(&lock->held, &expected, 1);
}
static inline void hal_spin_lock(hal_spinlock *lock) {
    while (!hal_spin_trylock(lock)) {
        while (hal_atomic_u32_load(&lock->held)) hal_cpu_relax();
    }
}
static inline void hal_spin_unlock(hal_spinlock *lock) {
    hal_atomic_u32_store(&lock->held, 0);
}
static inline uint64_t hal_spin_lock_irqsave(hal_spinlock *lock) {
    uint64_t state = irq_save(); hal_spin_lock(lock); return state;
}
static inline void hal_spin_unlock_irqrestore(hal_spinlock *lock, uint64_t state) {
    hal_spin_unlock(lock); irq_restore(state);
}
#endif
