#include <timer.h>
#include <panic.h>
uint64_t timer_ticks(void) { return hal_time_ticks(); }
void timer_wait(unsigned int ticks) { KASSERT(hal_time_wait_ticks(ticks)); }
