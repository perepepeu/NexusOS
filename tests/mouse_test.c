#include <mouse_core.h>
#include <ps2_mouse.h>
#include <assert.h>
#include <stdio.h>
static struct mouse_sample packet(struct ps2_mouse_decoder *d,uint8_t a,uint8_t b,uint8_t c,uint8_t z) {
    struct mouse_sample s={0};assert(!ps2_mouse_decode(d,a,1,&s));assert(!ps2_mouse_decode(d,b,1,&s));
    bool done=ps2_mouse_decode(d,c,1,&s);if (d->id) { assert(!done);done=ps2_mouse_decode(d,z,1,&s); }
    assert(done);return s;
}
int main(void) {
    struct ps2_mouse_decoder d;assert(!ps2_mouse_decoder_init(&d,2));assert(ps2_mouse_decoder_init(&d,0));
    struct mouse_sample s=packet(&d,0x08,200,100,0);assert(s.dx==200 && s.dy==-100 && !s.wheel && !s.buttons);
    s=packet(&d,0x3f,0xff,0x80,0);assert(s.dx==-1 && s.dy==128 && s.buttons==7);
    s=packet(&d,0x38,0,0,0);assert(s.dx==-256 && s.dy==256);
    s=packet(&d,0x49,255,1,0);assert(!s.dx && s.dy==-1 && s.buttons==1 && (s.flags&MOUSE_OVERFLOW));
    s=packet(&d,0x8a,1,255,0);assert(s.dx==1 && !s.dy && s.buttons==2 && d.overflow==2);
    assert(!ps2_mouse_decode(&d,0,2,&s));s=packet(&d,0x08,8,8,0);assert((s.flags&MOUSE_SYNC_LOST) && s.dx==8 && s.dy==-8);
    assert(!ps2_mouse_decode(&d,8,3,&s));assert(!ps2_mouse_decode(&d,8,20,&s));
    assert(!ps2_mouse_decode(&d,2,20,&s));assert(ps2_mouse_decode(&d,3,20,&s) && (s.flags&MOUSE_SYNC_LOST) && s.dx==2 && s.dy==-3);
    ps2_mouse_decoder_error(&d);s=packet(&d,0x08,1,2,0);assert(s.flags&MOUSE_SYNC_LOST);
    assert(ps2_mouse_decoder_init(&d,3));s=packet(&d,0x0c,0,0,0xff);assert(s.wheel==-1 && s.buttons==MOUSE_MIDDLE);
    s=packet(&d,8,0,0,0x80);assert(s.wheel==-128);s=packet(&d,8,0,0,127);assert(s.wheel==127);
    assert(ps2_mouse_decoder_init(&d,4));s=packet(&d,8,0,0,15);assert(s.wheel==-1);
    assert(!ps2_mouse_decode(&d,8,0,&s));assert(!ps2_mouse_decode(&d,0,0,&s));assert(!ps2_mouse_decode(&d,0,0,&s));assert(!ps2_mouse_decode(&d,0xc0,0,&s));
    s=packet(&d,8,0,0,7);assert(s.wheel==7 && (s.flags&MOUSE_SYNC_LOST));
    struct mouse_state q;struct mouse_event e;
    assert(!mouse_core_init(&q,0,1));assert(!mouse_core_init(&q,UINT32_MAX,1));assert(mouse_core_init(&q,64,48));
    assert(!mouse_core_submit(&q,(struct mouse_sample){0},0));
    assert(mouse_core_submit(&q,(struct mouse_sample){INT32_MAX,INT32_MAX,1,MOUSE_LEFT,0},100));
    assert(mouse_core_read(&q,&e) && e.x==63 && e.y==47 && e.changed==1 && e.buttons==1 && e.timestamp_ns==100);
    assert(mouse_core_submit(&q,(struct mouse_sample){INT32_MIN,INT32_MIN,-1,0,0},200));
    assert(mouse_core_read(&q,&e) && e.x==0 && e.y==0 && e.changed==1 && !e.buttons);
    assert(mouse_core_bounds(&q,1,1,300));assert(mouse_core_read(&q,&e) && !e.x && !e.y && (e.flags&MOUSE_BOUNDS_CHANGED));
    assert(mouse_core_init(&q,INT32_MAX,INT32_MAX));assert(mouse_core_submit(&q,(struct mouse_sample){INT32_MAX,INT32_MAX,0,0,0},0));
    assert(mouse_core_read(&q,&e) && e.x==INT32_MAX-1 && e.y==INT32_MAX-1);
    assert(mouse_core_init(&q,64,48));
    for (unsigned int i=0;i<MOUSE_QUEUE_CAPACITY;++i) assert(mouse_core_submit(&q,(struct mouse_sample){1,1,0,MOUSE_LEFT,0},i));
    assert(mouse_core_submit(&q,(struct mouse_sample){0},100));assert(q.dropped==64 && q.count==1);
    assert(mouse_core_read(&q,&e) && !e.buttons && e.changed==MOUSE_LEFT && (e.flags&MOUSE_QUEUE_LOST));assert(!mouse_core_read(&q,&e));
    for (unsigned int n=0;n<200;++n) {
        assert(mouse_core_submit(&q,(struct mouse_sample){1,1,0,0,0},n));assert(mouse_core_read(&q,&e) && e.x==63 && e.y==47);
    }
    assert(!mouse_core_submit(&q,(struct mouse_sample){.buttons=8},0));assert(!mouse_core_submit(&q,(struct mouse_sample){.flags=16},0));
    puts("OK: PS/2 3/4-byte packets, 9-bit signs, buttons/wheel, overflow/gap/parity resync, bounded coordinates and queue loss/release snapshots.");
}
