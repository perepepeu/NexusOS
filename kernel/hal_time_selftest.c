#include <hal/timer.h>
#include <hal/calendar.h>
#include <hal/interrupts.h>
#include <panic.h>
#include <log.h>
void hal_time_selftest(void) {
    struct hal_timer_info before, after;
    KASSERT(hal_timer_info(&before) && before.source && before.physical_hz);
    KASSERT(before.logical_hz == HAL_TIME_HZ);
    uint64_t now = hal_time_monotonic_ns();
    KASSERT(hal_time_wait_ticks(3));
    KASSERT(hal_timer_info(&after) && after.logical_ticks - before.logical_ticks >= 3);
    KASSERT(after.physical_ticks > before.physical_ticks && after.monotonic_ns >= now);
    hal_interrupt_state_t state = hal_interrupt_save();
    KASSERT(hal_time_wait_ticks(0) && !hal_time_wait_ticks(1));
    KASSERT(!hal_interrupts_enabled()); hal_interrupt_restore(state);
    struct hal_calendar_time calendar;
    if (hal_calendar_read(&calendar)) KASSERT(hal_calendar_valid(&calendar));
    log_info("test", "HAL tempo: ticks logicos, monotono, espera e calendario: OK.");
}
