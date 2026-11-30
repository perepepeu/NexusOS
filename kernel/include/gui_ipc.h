#ifndef NEXUS_GUI_IPC_H
#define NEXUS_GUI_IPC_H
#include <gui_ipc_core.h>
#include <keyboard.h>
#include <mouse.h>
#include <address_space.h>
/* Supervisor only: never exported as a syscall. Task context, live PID. */
int64_t gui_ipc_start(uint64_t server);
int64_t gui_ipc_open(struct gui_connection *);
int64_t gui_ipc_send(uint64_t,const struct gui_message *);
int64_t gui_ipc_receive(uint64_t,struct gui_packet *,uint64_t timeout_ms);
int64_t gui_ipc_close(uint64_t);
/* Reaper and input calls may run with IRQs disabled. Never block. */
void gui_ipc_reap(uint64_t);
bool gui_input_active(void);
void gui_input_key(const struct key_event *);
void gui_input_mouse(const struct mouse_event *);
void gui_ipc_selftest(void);
int64_t gui_ipc_surface_room(uint64_t owner,uint64_t window);
int64_t gui_ipc_surface_event(uint64_t owner,uint64_t window,uint64_t handle,uint64_t generation,uint32_t width,uint32_t height);
int64_t sys_gui_open(struct address_space *,uint64_t out,uint64_t bytes);
int64_t sys_gui_send(struct address_space *,uint64_t endpoint,uint64_t message,uint64_t bytes);
int64_t sys_gui_receive(struct address_space *,uint64_t endpoint,uint64_t packet,uint64_t timeout_ms);
int64_t sys_gui_close(uint64_t);
#endif
