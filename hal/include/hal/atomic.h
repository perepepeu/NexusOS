#ifndef NEXUS_HAL_ATOMIC_H
#define NEXUS_HAL_ATOMIC_H
#include <stdbool.h>
#include <stdint.h>
/* Naturally aligned, lock-free storage only: never pack or copy live atomics.
 * Loads acquire, stores release, RMW acq_rel; failed CAS acquires and updates
 * expected. Initialization/ordinary access must precede publication. */
#define HAL_ATOMIC_INIT(value_) { .value = (value_) }
#define HAL_DEFINE_ATOMIC(bits, type) \
    typedef struct { type value; } hal_atomic_u##bits; \
    _Static_assert(__atomic_always_lock_free(sizeof(type), 0), "HAL atomics must be lock-free"); \
    static inline type hal_atomic_u##bits##_load(const hal_atomic_u##bits *a) { \
        return __atomic_load_n(&a->value, __ATOMIC_ACQUIRE); \
    } \
    static inline void hal_atomic_u##bits##_store(hal_atomic_u##bits *a, type value) { \
        __atomic_store_n(&a->value, value, __ATOMIC_RELEASE); \
    } \
    static inline type hal_atomic_u##bits##_exchange(hal_atomic_u##bits *a, type value) { \
        return __atomic_exchange_n(&a->value, value, __ATOMIC_ACQ_REL); \
    } \
    static inline type hal_atomic_u##bits##_fetch_add(hal_atomic_u##bits *a, type value) { \
        return __atomic_fetch_add(&a->value, value, __ATOMIC_ACQ_REL); \
    } \
    static inline bool hal_atomic_u##bits##_compare_exchange(hal_atomic_u##bits *a, type *expected, type value) { \
        return __atomic_compare_exchange_n(&a->value, expected, value, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE); \
    }
HAL_DEFINE_ATOMIC(32, uint32_t)
HAL_DEFINE_ATOMIC(64, uint64_t)
#undef HAL_DEFINE_ATOMIC
static inline void hal_compiler_barrier(void) { __atomic_signal_fence(__ATOMIC_SEQ_CST); }
static inline void hal_read_barrier(void) { __atomic_thread_fence(__ATOMIC_ACQUIRE); }
static inline void hal_write_barrier(void) { __atomic_thread_fence(__ATOMIC_RELEASE); }
static inline void hal_memory_barrier(void) { __atomic_thread_fence(__ATOMIC_SEQ_CST); }
#endif
