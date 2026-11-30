#ifndef NEXUS_PS2_MOUSE_H
#define NEXUS_PS2_MOUSE_H
#include <mouse.h>
struct ps2_mouse_decoder {
    uint8_t packet[4],index,id,pending;
    uint64_t last_tick,desync,overflow;
};
enum hal_device_error ps2_mouse_start(uint8_t *id);
bool ps2_mouse_decoder_init(struct ps2_mouse_decoder *,uint8_t id);
void ps2_mouse_decoder_error(struct ps2_mouse_decoder *);
bool ps2_mouse_decode(struct ps2_mouse_decoder *,uint8_t,uint64_t tick,struct mouse_sample *);
#endif
