#ifndef NEXUS_TIMER_H
#define NEXUS_TIMER_H
#include <hal/time.h>
/* Compatibility API; both use logical ticks, never physical IRQ counters. */
uint64_t timer_ticks(void);
void timer_wait(unsigned int ticks);
#endif
