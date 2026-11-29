#include <fat32_internal.h>
#include <hal/calendar.h>
bool fat32_rtc(uint16_t *date, uint16_t *time) {
    struct hal_calendar_time calendar;
    if (!date || !time || !hal_calendar_read(&calendar) ||
            calendar.year < 1980 || calendar.year > 2107) return false;
    *date = (uint16_t)(((calendar.year - 1980) << 9) | (calendar.month << 5) | calendar.day);
    *time = (uint16_t)((calendar.hour << 11) | (calendar.minute << 5) | (calendar.second / 2));
    return true;
}
