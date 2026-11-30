#ifndef NEXUS_USER_GUI_IPC_H
#define NEXUS_USER_GUI_IPC_H
#include <syscall.h>
#include <gui_ipc_abi.h>
static inline int64_t gui_open(struct gui_connection *out) { return nexus_syscall3(USER_SYSCALL_GUI_OPEN,(uintptr_t)out,sizeof *out,0); }
static inline int64_t gui_send(uint64_t endpoint,const struct gui_message *m) { return nexus_syscall3(USER_SYSCALL_GUI_SEND,endpoint,(uintptr_t)m,sizeof *m); }
static inline int64_t gui_receive(uint64_t endpoint,struct gui_packet *out,uint64_t timeout_ms) { return nexus_syscall3(USER_SYSCALL_GUI_RECEIVE,endpoint,(uintptr_t)out,timeout_ms); }
static inline int64_t gui_close(uint64_t endpoint) { return nexus_syscall3(USER_SYSCALL_GUI_CLOSE,endpoint,0,0); }
#endif
