#ifndef NEXUS_HAL_CALENDAR_H
#define NEXUS_HAL_CALENDAR_H
#include <stdbool.h>
#include <stdint.h>
struct hal_calendar_time {
    uint16_t year;
    uint8_t month, day, hour, minute, second;
};
bool hal_calendar_valid(const struct hal_calendar_time *time);
/* Firmware calendar, not a monotonic clock. No timezone conversion. False
 * means unavailable/unstable/invalid; preserve the caller's output on failure. */
bool hal_calendar_read(struct hal_calendar_time *out);
#endif
