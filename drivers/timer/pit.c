#include <platform/timer.h>
#include <hal/io.h>
static bool pit_configure(void *context, uint32_t requested_hz, uint32_t *configured_hz) {
    (void)context;
    if (!configured_hz || !requested_hz || requested_hz > 1193182) return false;
    uint32_t divisor = 1193182 / requested_hz;
    if (!divisor || divisor > 65536) return false;
    /* Channel 0, lo/hi divisor, square wave. Zero encodes divisor 65536. */
    outb(0x43, 0x36); outb(0x40, (uint8_t)divisor); outb(0x40, (uint8_t)(divisor >> 8));
    *configured_hz = 1193182 / divisor; return true;
}
static const struct hal_timer_source pit = {"PIT", 0, pit_configure, 0};
const struct hal_timer_source *platform_timer_source(void) { return &pit; }
