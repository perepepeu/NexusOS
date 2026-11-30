#ifndef NEXUS_MOUSE_H
#define NEXUS_MOUSE_H
#include <hal/device.h>
enum { MOUSE_LEFT=1,MOUSE_RIGHT=2,MOUSE_MIDDLE=4,MOUSE_QUEUE_CAPACITY=64 };
enum { MOUSE_SYNC_LOST=1,MOUSE_OVERFLOW=2,MOUSE_QUEUE_LOST=4,MOUSE_BOUNDS_CHANGED=8 };
/* Transport-neutral relative input: +x right, +y down, +wheel down.
 * Future USB producers can use this sample without PS/2 packet knowledge. */
struct mouse_sample { int32_t dx,dy,wheel;uint8_t buttons,flags; };
struct mouse_event {
    uint64_t sequence,timestamp_ns;
    int32_t x,y,dx,dy,wheel;
    uint8_t buttons,changed,flags;
};
struct mouse_info {
    uint32_t width,height;int32_t x,y;uint8_t buttons,protocol;
    uint64_t events,dropped,desync,overflow,irq_count;
    bool ready,wheel;
};
enum hal_device_error mouse_driver_init(uint32_t width,uint32_t height);
bool mouse_read(struct mouse_event *);
bool mouse_set_bounds(uint32_t width,uint32_t height);
void mouse_snapshot(struct mouse_info *);
void mouse_selftest(void);
#endif
