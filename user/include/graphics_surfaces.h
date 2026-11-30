#ifndef NEXUS_USER_GRAPHICS_SURFACES_H
#define NEXUS_USER_GRAPHICS_SURFACES_H
#include <syscall.h>
#include <gui_surface_abi.h>
static inline int64_t gui_surface_create(uint64_t window,uint32_t width,uint32_t height) { struct gui_surface_request r={.window=window,.width=width,.height=height};return nexus_syscall3(USER_SYSCALL_GUI_SURFACE,GUI_SURFACE_CREATE,(uintptr_t)&r,sizeof r); }
static inline int64_t gui_surface_write(uint64_t handle,uint64_t offset,const void *data,uint32_t bytes) { struct gui_surface_request r={.handle=handle,.offset=offset,.buffer=(uintptr_t)data,.bytes=bytes};return nexus_syscall3(USER_SYSCALL_GUI_SURFACE,GUI_SURFACE_WRITE,(uintptr_t)&r,sizeof r); }
static inline int64_t gui_surface_commit(uint64_t handle) { struct gui_surface_request r={.handle=handle};return nexus_syscall3(USER_SYSCALL_GUI_SURFACE,GUI_SURFACE_COMMIT,(uintptr_t)&r,sizeof r); }
static inline int64_t gui_surface_destroy(uint64_t handle) { struct gui_surface_request r={.handle=handle};return nexus_syscall3(USER_SYSCALL_GUI_SURFACE,GUI_SURFACE_DESTROY,(uintptr_t)&r,sizeof r); }
#endif
