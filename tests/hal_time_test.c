#include <hal/time_core.h>
#include <hal/timer.h>
#include <hal/interrupts.h>
#include <platform/timer.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

static bool enabled = true, masked = true, configure_failure, unmask_failure;
static hal_irq_handler irq_handler;
static void *irq_context;
static unsigned int configure_calls, notifications, waits;
hal_interrupt_state_t hal_interrupt_save(void) { bool old = enabled; enabled = false; return old ? 512:0; }
void hal_interrupt_restore(hal_interrupt_state_t state) { enabled = (state & 512) != 0; }
bool hal_interrupts_enabled(void) { return enabled; }
unsigned int hal_irq_count(void) { return 16; }
bool hal_irq_register(unsigned int line, hal_irq_handler handler, void *context) {
    assert(!enabled && line == 5);
    if (irq_handler) return false;
    irq_handler = handler; irq_context = context; return true;
}
bool hal_irq_unregister(unsigned int line, hal_irq_handler handler, void *context) {
    assert(!enabled && line == 5 && handler == irq_handler && context == irq_context);
    masked = true; irq_handler = NULL; return true;
}
bool hal_irq_mask(unsigned int line, bool selected) {
    assert(!enabled && line == 5);
    if (!selected && unmask_failure) return false;
    masked = selected; return true;
}
static void interrupt(void) { assert(!enabled && !masked && irq_handler); irq_handler(5, irq_context); }
void hal_wait_interrupt(void) {
    assert(enabled); ++waits; enabled = false; interrupt(); enabled = true;
}
static bool configure(void *context, uint32_t hz, uint32_t *actual) {
    assert(context == &configure_calls && !enabled && masked);
    ++configure_calls;
    if (configure_failure) return false;
    *actual = hz; return true;
}
static void notify(uint64_t tick, void *context) {
    assert(context == &notifications && !enabled && tick == notifications + 1);
    ++notifications;
}
static void accounting(void) {
    struct hal_time_state state;
    assert(!hal_time_core_init(NULL, 100) && !hal_time_core_init(&state, 0));
    assert(!hal_time_core_init(&state, 1000000001));
    const unsigned int rates[] = {1,3,19,100,200,1024};
    for (unsigned int r = 0; r < sizeof rates / sizeof *rates; ++r) {
        assert(hal_time_core_init(&state, rates[r]));
        uint64_t previous = 0; unsigned int ticks = 0;
        for (unsigned int i = 0; i < rates[r]; ++i) {
            ticks += hal_time_core_advance(&state);
            assert(state.monotonic_ns >= previous); previous = state.monotonic_ns;
        }
        assert(ticks == 100 && state.logical_ticks == 100 && state.physical_ticks == rates[r]);
        assert(state.monotonic_ns == 1000000000 && !state.ns_fraction && !state.logical_fraction);
    }
    assert(hal_time_core_init(&state, 3));
    hal_time_core_advance(&state); assert(state.monotonic_ns == 333333333 && state.logical_ticks == 33);
    hal_time_core_advance(&state); assert(state.monotonic_ns == 666666666 && state.logical_ticks == 66);
    hal_time_core_advance(&state); assert(state.monotonic_ns == 1000000000 && state.logical_ticks == 100);
    assert(hal_time_core_init(&state, 100));
    state.physical_ticks = state.logical_ticks = UINT64_MAX; state.monotonic_ns = UINT64_MAX - 1;
    hal_time_core_advance(&state);
    assert(state.monotonic_ns == UINT64_MAX && !state.physical_ticks && !state.logical_ticks);
    hal_time_core_advance(&state); assert(state.monotonic_ns == UINT64_MAX);
    assert(hal_time_ms_to_ticks_ceil(0) == 0 && hal_time_ms_to_ticks_ceil(1) == 1);
    assert(hal_time_ms_to_ticks_ceil(10) == 1 && hal_time_ms_to_ticks_ceil(11) == 2);
    assert(hal_time_ms_to_ticks_ceil(UINT64_MAX) == UINT64_MAX / 10 + 1);
    assert(hal_time_ticks_to_ms(5) == 50 && hal_time_ticks_to_ms(100) == 1000);
    assert(hal_time_ticks_to_ms(UINT64_MAX) == UINT64_MAX);
}
static uint16_t ports[3];
static uint8_t values[3];
static unsigned int writes;
void outb(uint16_t port, uint8_t value) {
    assert(writes < 3); ports[writes] = port; values[writes++] = value;
}
static void pit(void) {
    const struct hal_timer_source *source = platform_timer_source(); uint32_t hz = 0;
    assert(source->irq_line == 0 && !strcmp(source->name, "PIT"));
    assert(!source->configure(NULL, 0, &hz) && !source->configure(NULL, 18, &hz));
    assert(!source->configure(NULL, 1193183, &hz) && !writes);
    assert(source->configure(NULL, 100, &hz) && hz == 100 && writes == 3);
    assert(ports[0] == 0x43 && values[0] == 0x36 && ports[1] == 0x40 && ports[2] == 0x40);
    assert(values[1] == (11931 & 255) && values[2] == (11931 >> 8));
    writes = 0; assert(source->configure(NULL, 1000000, &hz) && hz == 1193182);
}
static void runtime(void) {
    struct hal_timer_source source = {"fake", 5, configure, &configure_calls};
    struct hal_timer_info info;
    assert(!hal_timer_info(&info) && enabled && !hal_time_wait_ticks(0));
    assert(!hal_timer_start(&source, 200, notify, &notifications));
    enabled = false;
    assert(!hal_timer_start(NULL, 200, notify, NULL));
    assert(!hal_timer_start(&source, 0, notify, NULL) && configure_calls == 0);
    configure_failure = true;
    assert(!hal_timer_start(&source, 200, notify, &notifications) && !irq_handler && masked);
    configure_failure = false; unmask_failure = true;
    assert(!hal_timer_start(&source, 200, notify, &notifications) && !irq_handler && masked);
    unmask_failure = false;
    assert(hal_timer_start(&source, 200, notify, &notifications) && !masked && !enabled);
    assert(hal_timer_is_irq(5) && !hal_timer_is_irq(0));
    unsigned int calls = configure_calls;
    assert(!hal_timer_start(&source, 100, notify, NULL) && configure_calls == calls);
    for (unsigned int i = 0; i < 200; ++i) interrupt();
    assert(notifications == 100 && hal_time_ticks() == 100 && hal_time_monotonic_ns() == 1000000000);
    assert(hal_timer_info(&info) && info.physical_ticks == 200 && info.logical_ticks == 100);
    assert(info.physical_hz == 200 && info.logical_hz == 100 && !strcmp(info.source, "fake"));
    assert(!hal_time_wait_ticks(1) && !enabled && !waits && hal_time_wait_ticks(0));
    enabled = true; assert(hal_time_wait_ticks(3) && enabled && waits == 6 && notifications == 103);
    assert(hal_timer_info(&info) && enabled && info.monotonic_ns == 1030000000);
}
int main(void) {
    accounting(); pit(); runtime();
    puts("OK: physical/logical clocks, rational fractions, monotonic saturation, conversions, PIT divisor, startup rollback and waits.");
}
