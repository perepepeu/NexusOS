#include <hal/timer.h>
#include <hal/time_core.h>
#include <hal/interrupts.h>
#include <hal/cpu.h>
#include <stddef.h>
static struct hal_time_state clock;
static struct hal_timer_source source;
static hal_timer_tick_handler tick_handler;
static void *tick_context;
static bool ready;

static void periodic_irq(unsigned int line, void *context) {
    (void)context;
    if (!ready || line != source.irq_line) return;
    uint64_t previous = clock.logical_ticks;
    unsigned int elapsed = hal_time_core_advance(&clock);
    if (tick_handler)
        for (unsigned int i = 1; i <= elapsed; ++i) tick_handler(previous + i, tick_context);
}
bool hal_timer_start(const struct hal_timer_source *selected, uint32_t frequency_hz,
        hal_timer_tick_handler handler, void *context) {
    if (ready || hal_interrupts_enabled() || !selected || !selected->name ||
            !selected->configure || !frequency_hz || frequency_hz > HAL_NANOSECONDS_PER_SECOND ||
            selected->irq_line >= hal_irq_count()) return false;
    if (!hal_irq_register(selected->irq_line, periodic_irq, NULL)) return false;
    uint32_t configured_hz = 0;
    if (!hal_irq_mask(selected->irq_line, true) ||
            !selected->configure(selected->context, frequency_hz, &configured_hz) ||
            !hal_time_core_init(&clock, configured_hz)) {
        (void)hal_irq_unregister(selected->irq_line, periodic_irq, NULL); return false;
    }
    source = *selected; tick_handler = handler; tick_context = context; ready = true;
    if (!hal_irq_mask(source.irq_line, false)) {
        ready = false;
        (void)hal_irq_unregister(source.irq_line, periodic_irq, NULL); return false;
    }
    return true;
}
bool hal_timer_info(struct hal_timer_info *out) {
    hal_interrupt_state_t state = hal_interrupt_save();
    bool ok = ready && out;
    if (ok) *out = (struct hal_timer_info){source.name, clock.source_hz, HAL_TIME_HZ,
        clock.physical_ticks, clock.logical_ticks, clock.monotonic_ns};
    hal_interrupt_restore(state); return ok;
}
bool hal_timer_is_irq(unsigned int line) { return ready && line == source.irq_line; }
uint64_t hal_time_ticks(void) {
    hal_interrupt_state_t state = hal_interrupt_save(); uint64_t value = clock.logical_ticks;
    hal_interrupt_restore(state); return value;
}
uint64_t hal_time_monotonic_ns(void) {
    hal_interrupt_state_t state = hal_interrupt_save(); uint64_t value = clock.monotonic_ns;
    hal_interrupt_restore(state); return value;
}
bool hal_time_wait_ticks(uint64_t ticks) {
    if (!ready) return false;
    if (!ticks) return true;
    if (!hal_interrupts_enabled()) return false;
    uint64_t start = hal_time_ticks();
    while (hal_time_ticks() - start < ticks) hal_wait_interrupt();
    return true;
}
