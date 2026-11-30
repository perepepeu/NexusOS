#ifndef NEXUS_SURFACES_H
#define NEXUS_SURFACES_H
#include <graphics2d.h>
enum { SURFACE_MAX=16,SURFACE_TOKENS=64,SURFACE_TOTAL_MAX=32*1024*1024,SURFACE_OWNER_MAX=16*1024*1024,SURFACE_BUFFER_MAX=8*1024*1024 };
struct surface_memory { void *(*allocate)(void *,size_t);void (*release)(void *,void *,size_t); };
struct surface_object {
    uint64_t id,owner,window,generation;
    struct gfx_surface buffers[2];
    size_t written;unsigned int front,refs,readers;
    bool retired,published,back_opaque,opaque;
};
struct surface_token { uint64_t id,object,holder;bool view; };
struct surface_pool {
    struct surface_object objects[SURFACE_MAX];struct surface_token tokens[SURFACE_TOKENS];
    struct surface_memory memory;void *context;uint64_t serial,token_serial;size_t bytes;
};
struct surface_ref { uint64_t object,token; };
struct surface_view { struct gfx_surface surface;uint64_t object,token,generation;bool opaque; };
/* Caller serializes metadata. A view is immutable until released; collecting
 * retired objects never frees buffers with an outstanding ref/view token. */
bool surfaces_init(struct surface_pool *,struct surface_memory,void *);
int64_t surface_create(struct surface_pool *,uint64_t owner,uint64_t window,uint32_t width,uint32_t height);
int64_t surface_write(struct surface_pool *,uint64_t owner,uint64_t handle,size_t offset,const void *,size_t);
int64_t surface_commit(struct surface_pool *,uint64_t owner,uint64_t handle);
int64_t surface_retire(struct surface_pool *,uint64_t owner,uint64_t handle);
void surfaces_reap(struct surface_pool *,uint64_t owner);
void surfaces_retire_window(struct surface_pool *,uint64_t window);
bool surface_hold(struct surface_pool *,uint64_t handle,uint64_t holder,struct surface_ref *);
bool surface_drop(struct surface_pool *,struct surface_ref *);
bool surface_acquire(struct surface_pool *,const struct surface_ref *,struct surface_view *);
bool surface_release(struct surface_pool *,struct surface_view *);
size_t surfaces_collect(struct surface_pool *);
const struct surface_object *surface_info(const struct surface_pool *,uint64_t);
#endif
