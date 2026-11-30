#include <mouse_core.h>
static bool dimensions(uint32_t w,uint32_t h) { return w && h && w<=INT32_MAX && h<=INT32_MAX; }
static int32_t clamp(int64_t v,uint32_t extent) { return v<0 ? 0:v>=(int64_t)extent ? (int32_t)extent-1:(int32_t)v; }
bool mouse_core_init(struct mouse_state *s,uint32_t w,uint32_t h) {
    if (!s || !dimensions(w,h)) return false;
    *s=(struct mouse_state){.width=w,.height=h,.x=(int32_t)(w/2),.y=(int32_t)(h/2)};return true;
}
bool mouse_core_submit(struct mouse_state *s,struct mouse_sample sample,uint64_t stamp) {
    if (!s || !dimensions(s->width,s->height) || (sample.buttons&~7u) || (sample.flags&~15u)) return false;
    if (!sample.dx && !sample.dy && !sample.wheel && sample.buttons==s->buttons && !sample.flags) return false;
    int32_t x=clamp((int64_t)s->x+sample.dx,s->width),y=clamp((int64_t)s->y+sample.dy,s->height);
    if (s->count==MOUSE_QUEUE_CAPACITY) { s->dropped+=s->count;s->head=s->count=0;sample.flags|=MOUSE_QUEUE_LOST; }
    struct mouse_event event={.sequence=++s->sequence,.timestamp_ns=stamp,.x=x,.y=y,.dx=sample.dx,.dy=sample.dy,
        .wheel=sample.wheel,.buttons=sample.buttons,.changed=(uint8_t)(sample.buttons^s->buttons),.flags=sample.flags};
    s->x=x;s->y=y;s->buttons=sample.buttons;s->queue[(s->head+s->count)%MOUSE_QUEUE_CAPACITY]=event;++s->count;return true;
}
bool mouse_core_bounds(struct mouse_state *s,uint32_t w,uint32_t h,uint64_t stamp) {
    if (!s || !dimensions(w,h) || !dimensions(s->width,s->height)) return false;
    s->width=w;s->height=h;
    return mouse_core_submit(s,(struct mouse_sample){.buttons=s->buttons,.flags=MOUSE_BOUNDS_CHANGED},stamp);
}
bool mouse_core_read(struct mouse_state *s,struct mouse_event *out) {
    if (!s || !out || !s->count) return false;
    *out=s->queue[s->head];s->head=(s->head+1)%MOUSE_QUEUE_CAPACITY;--s->count;return true;
}
