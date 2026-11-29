#ifndef NEXUS_HAL_TIMER_H
#define NEXUS_HAL_TIMER_H
#include <hal/time.h>
struct hal_timer_source {
    const char *name;
    unsigned int irq_line;
    /* Return the configured nominal IRQ rate. Device oscillator error is not
     * calibrated here. Failure must leave the source safe while IRQ masked. */
    bool (*configure)(void *context, uint32_t requested_hz, uint32_t *configured_hz);
    void *context;
};
struct hal_timer_info {
    const char *source;
    uint32_t physical_hz, logical_hz;
    uint64_t physical_ticks, logical_ticks, monotonic_ns;
};
typedef void (*hal_timer_tick_handler)(uint64_t logical_tick, void *context);
/* One boot-time start, with CPU IRQs disabled. Source/name/context must remain
 * valid. Callback runs for each logical tick, before controller EOI; no sleep
 * or preemption inside it. Source reconfiguration after start is rejected. */
bool hal_timer_start(const struct hal_timer_source *source, uint32_t frequency_hz,
    hal_timer_tick_handler handler, void *context);
bool hal_timer_info(struct hal_timer_info *out);
bool hal_timer_is_irq(unsigned int line);
#endif
