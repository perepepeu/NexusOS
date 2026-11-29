#ifndef NEXUS_HAL_TIME_H
#define NEXUS_HAL_TIME_H
#include <stdbool.h>
#include <stdint.h>
/* Stable logical rate used by process deadlines and the existing ticks ABI.
 * Hardware interrupt frequency is a separate property of the clock source. */
enum { HAL_TIME_HZ = 100 };
#define HAL_NANOSECONDS_PER_SECOND 1000000000ull
uint64_t hal_time_ticks(void);
uint64_t hal_time_monotonic_ns(void);
uint64_t hal_time_ms_to_ticks_ceil(uint64_t milliseconds);
uint64_t hal_time_ticks_to_ms(uint64_t ticks); /* Saturates on overflow. */
/* Bootstrap/power wait only; positive waits require IRQs enabled. Blocking
 * tasks use the scheduler. False before clock startup or with IRQs masked. */
bool hal_time_wait_ticks(uint64_t ticks);
#endif
