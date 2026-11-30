#ifndef NEXUS_GRAPHICS_SURFACES_H
#define NEXUS_GRAPHICS_SURFACES_H
#include <hal/memory.h>
struct comp_surfaces;
void graphics_surfaces_reap(uint64_t owner);
void graphics_surfaces_retire_owner(uint64_t owner);
void graphics_surfaces_retire_window(uint64_t window);
void graphics_surfaces_end_session(void);
void graphics_surfaces_collect(void);
size_t graphics_surfaces_bytes(void);
const struct comp_surfaces *graphics_surface_provider(void);
int64_t sys_gui_surface(struct address_space *,uint64_t op,uint64_t request,uint64_t bytes);
#endif
