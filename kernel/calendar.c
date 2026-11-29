#include <hal/calendar.h>
bool hal_calendar_valid(const struct hal_calendar_time *time) {
    if (!time || !time->year || time->year > 9999 || !time->month || time->month > 12 ||
            !time->day || time->hour > 23 || time->minute > 59 || time->second > 59) return false;
    static const unsigned int days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    bool leap = !(time->year % 4) && (time->year % 100 || !(time->year % 400));
    return time->day <= days[time->month - 1] + (time->month == 2 && leap);
}
