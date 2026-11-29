#ifndef NEXUS_HAL_TIME_CORE_H
#define NEXUS_HAL_TIME_CORE_H
#include <hal/time.h>
/* Pure clock accounting; caller serializes updates and snapshots. Counter
 * ticks wrap unsigned; monotonic nanoseconds saturate instead of decreasing. */
struct hal_time_state {
    uint64_t physical_ticks, logical_ticks, monotonic_ns;
    uint64_t logical_fraction, ns_fraction;
    uint32_t source_hz;
};
bool hal_time_core_init(struct hal_time_state *state, uint32_t source_hz);
unsigned int hal_time_core_advance(struct hal_time_state *state);
#endif
