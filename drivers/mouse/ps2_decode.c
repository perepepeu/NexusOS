#include <ps2_mouse.h>
bool ps2_mouse_decoder_init(struct ps2_mouse_decoder *d,uint8_t id) {
    if (!d || (id!=0 && id!=3 && id!=4)) return false;
    *d=(struct ps2_mouse_decoder){.id=id};return true;
}
void ps2_mouse_decoder_error(struct ps2_mouse_decoder *d) {
    if (!d) return;
    d->index=0;d->pending|=MOUSE_SYNC_LOST;++d->desync;
}
bool ps2_mouse_decode(struct ps2_mouse_decoder *d,uint8_t byte,uint64_t tick,struct mouse_sample *out) {
    if (!d || !out || (d->id!=0 && d->id!=3 && d->id!=4)) return false;
    if (d->index && tick-d->last_tick>10) ps2_mouse_decoder_error(d);
    d->last_tick=tick;
    if (!d->index && !(byte&8)) { ps2_mouse_decoder_error(d);return false; }
    d->packet[d->index++]=byte;
    if (d->index<(d->id==0 ? 3:4)) return false;
    d->index=0;
    if (d->id==4 && (d->packet[3]&0xc0)) { ps2_mouse_decoder_error(d);return false; }
    uint8_t header=d->packet[0];int32_t dx=d->packet[1]-((header&0x10) ? 256:0),dy=d->packet[2]-((header&0x20) ? 256:0);
    int32_t wheel=0;
    if (d->id==3) wheel=d->packet[3]-((d->packet[3]&0x80) ? 256:0);
    if (d->id==4) wheel=(d->packet[3]&15)-((d->packet[3]&8) ? 16:0);
    uint8_t flags=d->pending;d->pending=0;
    if (header&0xc0) { ++d->overflow;flags|=MOUSE_OVERFLOW|MOUSE_SYNC_LOST;if (header&0x40) dx=0;if (header&0x80) dy=0; }
    *out=(struct mouse_sample){dx,-dy,wheel,(uint8_t)(header&7),flags};return true;
}
