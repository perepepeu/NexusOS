#include <platform/boot.h>
#include <platform/interrupt_controller.h>
#include <platform/timer.h>
#include <hal/interrupts.h>
#include <panic.h>
#include <log.h>
void platform_early_init(hal_timer_tick_handler tick,void *context) {
    KASSERT(!hal_interrupts_enabled());
    KASSERT(platform_irq_controller_init());
    KASSERT(hal_timer_start(platform_timer_source(),HAL_TIME_HZ,tick,context));
    struct hal_timer_info timer;KASSERT(hal_timer_info(&timer));
    log_info("irq","PIC remapeado: 32-47. %s: %u Hz, IRQ0 habilitada.",timer.source,timer.physical_hz);
    hal_interrupt_enable();log_info("irq","Interrupcoes habilitadas.");
}
