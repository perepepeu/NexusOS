#ifndef NEXUS_PLATFORM_BOOT_H
#define NEXUS_PLATFORM_BOOT_H
#include <hal/timer.h>
/* CPU tables/policy/routing already initialized, IRQs still masked. */
void platform_early_init(hal_timer_tick_handler,void *context);
#endif
