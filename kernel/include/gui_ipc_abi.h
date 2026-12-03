#ifndef NEXUS_GUI_IPC_ABI_H
#define NEXUS_GUI_IPC_ABI_H
#include <stdint.h>
/* NGP event transport 0.1, little endian; no pointers or sender-supplied PID.
 * Header offsets match the graphics plan. Fixed 64-byte initial messages. */
#define GUI_IPC_VERSION_MAJOR 0
#define GUI_IPC_VERSION_MINOR 1
#define GUI_IPC_CAPACITY 64
#define GUI_IPC_CLIENTS 16
#define GUI_IPC_WINDOWS 8
#define GUI_IPC_WAIT_FOREVER UINT64_MAX
enum gui_opcode {
    GUI_REQUEST_CREATE=32,GUI_REQUEST_CLOSE,GUI_REQUEST_RESIZE,
    GUI_REQUEST_MINIMIZE,GUI_REQUEST_MAXIMIZE,GUI_REQUEST_RESTORE,
    GUI_REQUEST_TITLE_CHUNK,GUI_REQUEST_ICON,
    GUI_REQUEST_DESKTOP=40,
    GUI_SERVER_CAPTURE=48,GUI_SERVER_ROUTE,GUI_SERVER_IDENTIFY,GUI_SERVER_ALLOCATE,GUI_SERVER_CAPACITY,
    GUI_EVENT_KEY=256,GUI_EVENT_MOVE,GUI_EVENT_BUTTON,GUI_EVENT_SCROLL,
    GUI_EVENT_FOCUS,GUI_EVENT_CREATED,GUI_EVENT_CLOSED,GUI_EVENT_RESIZED,
    GUI_EVENT_MINIMIZED,GUI_EVENT_MAXIMIZED,GUI_EVENT_RESTORED,GUI_EVENT_LOST,GUI_EVENT_DISCONNECTED,GUI_EVENT_MOVED,GUI_EVENT_SURFACE,GUI_EVENT_DESKTOP
};
enum { GUI_MESSAGE_REQUEST=0,GUI_MESSAGE_EVENT=2 };
struct gui_message {
    uint16_t major,minor,opcode,flags;
    uint32_t bytes,reserved;
    uint64_t request_id,epoch,object;
    int32_t data[6];
};
struct gui_packet { uint64_t sender,sequence,timestamp_ns;struct gui_message message; };
struct gui_connection { uint64_t handle,epoch; };
_Static_assert(sizeof(struct gui_message)==64,"NGP message ABI");
_Static_assert(sizeof(struct gui_packet)==88,"NGP packet ABI");
/* Key: physical key, logical action, modifiers, scalar, extra scalar, pressed.
 * Move: x,y,dx,dy,buttons,input flags. Button: x,y,buttons,changed,0,input flags.
 * Scroll: x,y,wheel,buttons,0,input flags. Focus: 0/1,0... .
 * Create/resize: width,height,0... . Other lifecycle messages: all zero.
 * LOST: count (saturated INT32_MAX),0...; clear held-key/button assumptions. */
#endif
