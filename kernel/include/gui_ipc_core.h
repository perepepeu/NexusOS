#ifndef NEXUS_GUI_IPC_CORE_H
#define NEXUS_GUI_IPC_CORE_H
#include <gui_ipc_abi.h>
#include <syscall_abi.h>
#include <stdbool.h>
#include <stddef.h>
struct gui_queue { struct gui_packet items[GUI_IPC_CAPACITY];unsigned int head,count,before_loss;uint64_t lost; };
struct gui_endpoint { uint64_t owner,handle,last_request;struct gui_queue requests,events; };
struct gui_window { uint64_t handle,endpoint; };
struct gui_broker {
    uint64_t serial,epoch,server,server_handle,sequence,focus;
    unsigned int next_client;
    bool next_notice;
    bool capture_input,next_input,route_available;
    struct gui_packet route;
    struct gui_queue input;
    struct gui_queue notices;
    struct gui_endpoint clients[GUI_IPC_CLIENTS];
    struct gui_window windows[GUI_IPC_WINDOWS];
};
/* Serialized by the adapter; no allocation, hardware or blocking here. */
int64_t gui_core_start(struct gui_broker *,uint64_t server);
int64_t gui_core_open(struct gui_broker *,uint64_t actor);
int64_t gui_core_send(struct gui_broker *,uint64_t actor,uint64_t endpoint,const struct gui_message *,uint64_t now);
int64_t gui_core_receive(struct gui_broker *,uint64_t actor,uint64_t endpoint,struct gui_packet *);
int64_t gui_core_close(struct gui_broker *,uint64_t actor,uint64_t endpoint);
void gui_core_reap(struct gui_broker *,uint64_t owner);
bool gui_core_input(struct gui_broker *,const struct gui_message *,uint64_t now);
bool gui_core_access(const struct gui_broker *,uint64_t actor,uint64_t endpoint);
struct gui_message gui_message_new(uint16_t opcode,uint64_t epoch,uint64_t object);
int64_t gui_core_surface_room(struct gui_broker *,uint64_t owner,uint64_t window);
int64_t gui_core_surface_event(struct gui_broker *,uint64_t owner,uint64_t window,uint64_t surface,uint64_t generation,uint32_t width,uint32_t height,uint64_t now);
#endif
