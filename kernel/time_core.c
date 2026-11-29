#include <hal/time_core.h>
bool hal_time_core_init(struct hal_time_state *state, uint32_t hz) {
    if (!state || !hz || hz > HAL_NANOSECONDS_PER_SECOND) return false;
    *state = (struct hal_time_state){.source_hz = hz}; return true;
}
unsigned int hal_time_core_advance(struct hal_time_state *state) {
    if (!state || !state->source_hz) return 0;
    ++state->physical_ticks;
    state->logical_fraction += HAL_TIME_HZ;
    unsigned int elapsed = state->logical_fraction / state->source_hz;
    state->logical_fraction %= state->source_hz;
    state->logical_ticks += elapsed;
    uint64_t nanoseconds = HAL_NANOSECONDS_PER_SECOND / state->source_hz;
    state->ns_fraction += HAL_NANOSECONDS_PER_SECOND % state->source_hz;
    nanoseconds += state->ns_fraction / state->source_hz;
    state->ns_fraction %= state->source_hz;
    state->monotonic_ns = state->monotonic_ns > UINT64_MAX - nanoseconds ?
        UINT64_MAX : state->monotonic_ns + nanoseconds;
    return elapsed;
}
uint64_t hal_time_ms_to_ticks_ceil(uint64_t milliseconds) {
    return (milliseconds / 1000) * HAL_TIME_HZ +
        ((milliseconds % 1000) * HAL_TIME_HZ + 999) / 1000;
}
uint64_t hal_time_ticks_to_ms(uint64_t ticks) {
    uint64_t seconds = ticks / HAL_TIME_HZ, tail = (ticks % HAL_TIME_HZ) * 1000 / HAL_TIME_HZ;
    if (seconds > (UINT64_MAX - tail) / 1000) return UINT64_MAX;
    return seconds * 1000 + tail;
}
