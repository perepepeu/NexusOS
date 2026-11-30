#include <surfaces.h>
#include <syscall_abi.h>
#include <runtime.h>
static struct surface_object *object(struct surface_pool *p,uint64_t id) { for (size_t i=0;i<SURFACE_MAX;++i) if (id && p->objects[i].id==id) return &p->objects[i];return NULL; }
const struct surface_object *surface_info(const struct surface_pool *p,uint64_t id) { return p ? object((struct surface_pool *)p,id):NULL; }
static struct surface_token *token(struct surface_pool *p,uint64_t id) { for (size_t i=0;i<SURFACE_TOKENS;++i) if (id && p->tokens[i].id==id) return &p->tokens[i];return NULL; }
static struct surface_token *new_token(struct surface_pool *p,uint64_t obj,uint64_t holder,bool view) {
    if (!holder || p->token_serial==UINT64_MAX) return NULL;
    for (size_t i=0;i<SURFACE_TOKENS;++i) if (!p->tokens[i].id) { p->tokens[i]=(struct surface_token){++p->token_serial,obj,holder,view};return &p->tokens[i]; }
    return NULL;
}
bool surfaces_init(struct surface_pool *p,struct surface_memory memory,void *context) {
    if (!p || !memory.allocate || !memory.release || p->bytes) return false;
    /* Preserve counters across a clean restart so stale handles never revive. */
    uint64_t serial=p->serial,ts=p->token_serial;*p=(struct surface_pool){.memory=memory,.context=context,.serial=serial,.token_serial=ts};return true;
}
int64_t surface_create(struct surface_pool *p,uint64_t owner,uint64_t window,uint32_t w,uint32_t h) {
    if (!p || !p->memory.allocate || !owner || !window || !w || !h || w>1920 || h>1080) return -USER_EINVAL;
    size_t bytes=(size_t)w*h*4,owned=0;struct surface_object *slot=NULL;
    if (bytes>SURFACE_BUFFER_MAX || p->serial>=INT64_MAX) return -USER_ENOSPC;
    for (size_t i=0;i<SURFACE_MAX;++i) { if (p->objects[i].owner==owner) owned+=p->objects[i].buffers[0].bytes*2;if (!p->objects[i].id && !slot) slot=&p->objects[i]; }
    if (!slot || bytes*2>SURFACE_TOTAL_MAX-p->bytes || bytes*2>SURFACE_OWNER_MAX-owned) return -USER_ENOSPC;
    uint8_t *a=p->memory.allocate(p->context,bytes);if (!a) return -USER_ENOMEM;
    uint8_t *b=p->memory.allocate(p->context,bytes);if (!b) { p->memory.release(p->context,a,bytes);return -USER_ENOMEM; }
    memset(a,0,bytes);memset(b,0,bytes);
    *slot=(struct surface_object){.id=++p->serial,.owner=owner,.window=window,.buffers={{a,bytes,w,h,w*4,GFX_ARGB8888},{b,bytes,w,h,w*4,GFX_ARGB8888}},.back_opaque=true};
    p->bytes+=bytes*2;return (int64_t)slot->id;
}
int64_t surface_write(struct surface_pool *p,uint64_t owner,uint64_t handle,size_t offset,const void *data,size_t bytes) {
    struct surface_object *s=p ? object(p,handle):NULL;
    if (!s || s->owner!=owner || s->retired) return -USER_EACCES;
    size_t size=s->buffers[0].bytes;
    if (!data || !bytes || bytes>4096 || (offset&3) || (bytes&3) || offset!=s->written || offset>size || bytes>size-offset || (uintptr_t)data>UINTPTR_MAX-bytes) return -USER_EINVAL;
    struct gfx_surface *back=&s->buffers[1-s->front];memmove(back->pixels+offset,data,bytes);
    const uint8_t *pixels=data;for (size_t i=3;i<bytes;i+=4) if (pixels[i]!=255) s->back_opaque=false;
    s->written+=bytes;return 0;
}
int64_t surface_commit(struct surface_pool *p,uint64_t owner,uint64_t handle) {
    struct surface_object *s=p ? object(p,handle):NULL;
    if (!s || s->owner!=owner || s->retired) return -USER_EACCES;
    if (s->written!=s->buffers[0].bytes) return -USER_EINVAL;
    if (s->readers) return -USER_EBUSY;
    if (s->generation>=INT64_MAX) return -USER_ENOSPC;
    s->front=1-s->front;s->published=true;s->opaque=s->back_opaque;s->back_opaque=true;s->written=0;return (int64_t)++s->generation;
}
int64_t surface_retire(struct surface_pool *p,uint64_t owner,uint64_t handle) {
    struct surface_object *s=p ? object(p,handle):NULL;
    if (!s || s->owner!=owner || s->retired) return -USER_EACCES;
    s->retired=true;return 0;
}
void surfaces_retire_window(struct surface_pool *p,uint64_t window) { if (p && window) for (size_t i=0;i<SURFACE_MAX;++i) if (p->objects[i].window==window) p->objects[i].retired=true; }
void surfaces_reap(struct surface_pool *p,uint64_t owner) {
    if (!p || !owner) return;
    for (size_t i=0;i<SURFACE_MAX;++i) if (p->objects[i].owner==owner) p->objects[i].retired=true;
    for (size_t i=0;i<SURFACE_TOKENS;++i) if (p->tokens[i].holder==owner) {
        struct surface_object *s=object(p,p->tokens[i].object);
        if (s) { if (p->tokens[i].view) { if (s->readers) --s->readers; } else if (s->refs) --s->refs; }
        p->tokens[i]=(struct surface_token){0};
    }
}
bool surface_hold(struct surface_pool *p,uint64_t handle,uint64_t holder,struct surface_ref *out) {
    struct surface_object *s=p ? object(p,handle):NULL;
    if (!out || out->token || !s || s->retired || !s->published || s->refs==UINT32_MAX) return false;
    struct surface_token *t=new_token(p,handle,holder,false);if (!t) return false;
    ++s->refs;*out=(struct surface_ref){handle,t->id};return true;
}
bool surface_drop(struct surface_pool *p,struct surface_ref *ref) {
    if (!p || !ref) return false;
    struct surface_token *t=token(p,ref->token);bool ok=t && !t->view && t->object==ref->object;
    if (ok) { struct surface_object *s=object(p,t->object);if (s && s->refs) --s->refs;*t=(struct surface_token){0}; }
    *ref=(struct surface_ref){0};return ok;
}
bool surface_acquire(struct surface_pool *p,const struct surface_ref *ref,struct surface_view *out) {
    if (!p || !ref || !out || out->token) return false;
    struct surface_token *r=token(p,ref->token);
    struct surface_object *s=object(p,ref->object);if (!r || r->view || r->object!=ref->object || !s || !s->published || s->readers==UINT32_MAX) return false;
    struct surface_token *t=new_token(p,s->id,r->holder,true);if (!t) return false;
    ++s->readers;*out=(struct surface_view){s->buffers[s->front],s->id,t->id,s->generation,s->opaque};return true;
}
bool surface_release(struct surface_pool *p,struct surface_view *view) {
    if (!p || !view) return false;
    struct surface_token *t=token(p,view->token);bool ok=t && t->view && t->object==view->object;
    if (ok) { struct surface_object *s=object(p,t->object);if (s && s->readers) --s->readers;*t=(struct surface_token){0}; }
    *view=(struct surface_view){0};return ok;
}
size_t surfaces_collect(struct surface_pool *p) {
    if (!p) return 0;
    size_t freed=0;
    for (size_t i=0;i<SURFACE_MAX;++i) {
        struct surface_object *s=&p->objects[i];if (!s->id || !s->retired || s->refs || s->readers) continue;
        struct gfx_surface a=s->buffers[0],b=s->buffers[1];*s=(struct surface_object){0};p->bytes-=a.bytes*2;
        p->memory.release(p->context,a.pixels,a.bytes);p->memory.release(p->context,b.pixels,b.bytes);++freed;
    }
    return freed;
}
