#ifndef NEXUS_MOUSE_CORE_H
#define NEXUS_MOUSE_CORE_H
#include <mouse.h>
/* Caller serializes access; no hardware, allocation or IRQ policy here. */
struct mouse_state {
    struct mouse_event queue[MOUSE_QUEUE_CAPACITY];
    uint32_t width,height;int32_t x,y;uint8_t buttons;
    unsigned int head,count;uint64_t sequence,dropped;
};
bool mouse_core_init(struct mouse_state *,uint32_t,uint32_t);
bool mouse_core_bounds(struct mouse_state *,uint32_t,uint32_t,uint64_t stamp);
bool mouse_core_submit(struct mouse_state *,struct mouse_sample,uint64_t stamp);
bool mouse_core_read(struct mouse_state *,struct mouse_event *);
#endif
