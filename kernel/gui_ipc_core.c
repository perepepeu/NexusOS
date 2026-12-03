#include <gui_ipc_core.h>
#include <runtime.h>
#include <limits.h>
struct gui_message gui_message_new(uint16_t opcode,uint64_t epoch,uint64_t object) {
    return (struct gui_message){.major=0,.minor=1,.opcode=opcode,.flags=opcode>=GUI_EVENT_KEY ? GUI_MESSAGE_EVENT:GUI_MESSAGE_REQUEST,.bytes=64,.epoch=epoch,.object=object};
}
static uint64_t identifier(struct gui_broker *b) { return ++b->serial; }
static struct gui_endpoint *endpoint(struct gui_broker *b,uint64_t handle) {
    for (size_t i=0;i<GUI_IPC_CLIENTS;++i) if (b->clients[i].handle==handle && handle) return &b->clients[i];
    return NULL;
}
static struct gui_window *window(struct gui_broker *b,uint64_t handle) {
    for (size_t i=0;i<GUI_IPC_WINDOWS;++i) if (b->windows[i].handle==handle && handle) return &b->windows[i];
    return NULL;
}
bool gui_core_access(const struct gui_broker *b,uint64_t actor,uint64_t handle) {
    if (!actor || !handle || !b->server) return false;
    if (actor==b->server && handle==b->server_handle) return true;
    for (size_t i=0;i<GUI_IPC_CLIENTS;++i) if (b->clients[i].handle==handle && b->clients[i].owner==actor) return true;
    return false;
}
static void disconnect(struct gui_broker *b) {
    b->server=b->server_handle=b->focus=0;b->next_client=0;b->next_notice=false;
    memset(b->clients,0,sizeof b->clients);memset(b->windows,0,sizeof b->windows);
    memset(&b->notices,0,sizeof b->notices);
    memset(&b->input,0,sizeof b->input);b->capture_input=b->next_input=b->route_available=false;b->route=(struct gui_packet){0};
}
int64_t gui_core_start(struct gui_broker *b,uint64_t server) {
    if (!b || !server) return -USER_EINVAL;
    if (b->server) return -USER_EBUSY;
    /* IDs and epochs never recycle, including after disconnect. */
    if (b->serial>INT64_MAX-128 || b->epoch==UINT64_MAX) return -USER_ENOSPC;
    b->server=server;b->server_handle=identifier(b);++b->epoch;return 0;
}
int64_t gui_core_open(struct gui_broker *b,uint64_t actor) {
    if (!actor) return -USER_EACCES;
    if (!b->server) return -USER_ENOTCONN;
    if (actor==b->server) return (int64_t)b->server_handle;
    for (size_t i=0;i<GUI_IPC_CLIENTS;++i) if (b->clients[i].owner==actor) return (int64_t)b->clients[i].handle;
    if (b->serial>=INT64_MAX) return -USER_ENOSPC;
    for (size_t i=0;i<GUI_IPC_CLIENTS;++i) if (!b->clients[i].owner) {
        b->clients[i].owner=actor;b->clients[i].handle=identifier(b);return (int64_t)b->clients[i].handle;
    }
    return -USER_ENOSPC;
}
static bool zeros(const struct gui_message *m,unsigned int first) { for (unsigned int i=first;i<6;++i) if (m->data[i]) return false;return true; }
static bool dimensions(const struct gui_message *m) { return m->data[0]>0 && m->data[0]<=1920 && m->data[1]>0 && m->data[1]<=1080 && zeros(m,2); }
static bool valid(const struct gui_message *m,uint64_t epoch) {
    if (!m || m->major || m->minor!=1 || m->bytes!=64 || m->reserved || m->epoch!=epoch) return false;
    if (m->opcode==GUI_REQUEST_TITLE_CHUNK) {
        if (m->flags || !m->request_id || m->data[0]<0 || m->data[0]>127 || m->data[1]<0 || m->data[1]>16 || m->data[0]+m->data[1]>127) return false;
        const uint8_t *bytes=(const uint8_t *)&m->data[2];for (unsigned int i=(unsigned int)m->data[1];i<16;++i) if (bytes[i]) return false;
        return true;
    }
    if (m->opcode==GUI_REQUEST_ICON) return !m->flags && m->request_id && m->data[0]>=0 && m->data[0]<12 && zeros(m,1);
    if (m->opcode==GUI_REQUEST_DESKTOP) {
        if(m->flags || !m->request_id)return false;
        if(!m->data[0])return zeros(m,1);
        return m->data[0]==1 && m->data[1]>=0 && m->data[1]<=2 && m->data[2]>=0 && m->data[2]<=1 && m->data[3]>=0 && m->data[3]<=5000 && m->data[4]>=0 && m->data[4]<=1 && m->data[5]>=0 && m->data[5]<=1;
    }
    if (m->opcode>=GUI_REQUEST_CREATE && m->opcode<=GUI_REQUEST_RESTORE) {
        if (m->flags!=GUI_MESSAGE_REQUEST || !m->request_id) return false;
        return m->opcode==GUI_REQUEST_CREATE || m->opcode==GUI_REQUEST_RESIZE ? dimensions(m):zeros(m,0);
    }
    if (m->flags!=GUI_MESSAGE_EVENT || m->request_id) return false;
    switch (m->opcode) {
    case GUI_EVENT_CREATED:case GUI_EVENT_RESIZED:return dimensions(m);
    case GUI_EVENT_FOCUS:return (m->data[0]==0 || m->data[0]==1) && zeros(m,1);
    case GUI_EVENT_MOVED:return m->data[0]>=0 && m->data[0]<1920 && m->data[1]>=0 && m->data[1]<1080 && zeros(m,2);
    case GUI_EVENT_DESKTOP:
        if(m->data[0]==0)return m->data[1]>=0 && m->data[1]<=2 && m->data[2]>=0 && m->data[2]<=1 && m->data[3]>=0 && m->data[3]<=5000 && m->data[4]>=0 && m->data[4]<=1 && m->data[5]>=0 && m->data[5]<=1;
        if(m->data[0]==1)return m->data[1]>=0 && m->data[2]>=0 && m->data[3]>=0 && m->data[4]>=0 && m->data[5]>0;
        if(m->data[0]==2)return m->data[1]>=0 && m->data[1]<24 && m->data[2]>=0 && m->data[2]<60 && m->data[3]>=0 && m->data[3]<60 && m->data[4]>=0 && m->data[4]<=1 && m->data[5]>=0 && m->data[5]<=1;
        return m->data[0]==3 && m->data[1]>=-4095 && m->data[1]<=4095 && m->data[2]>=0 && m->data[2]<=1 && zeros(m,3);
    case GUI_EVENT_CLOSED:case GUI_EVENT_MINIMIZED:case GUI_EVENT_MAXIMIZED:case GUI_EVENT_RESTORED:return zeros(m,0);
    default:return false; /* Hardware and loss events are kernel-only. */
    }
}
static bool push(struct gui_broker *b,struct gui_queue *q,uint64_t sender,const struct gui_message *m,uint64_t now,bool motion) {
    if (motion && q->count) {
        unsigned int last=(q->head+q->count-1)%GUI_IPC_CAPACITY;
        struct gui_packet *p=&q->items[last];
        if (p->message.opcode==GUI_EVENT_MOVE && p->message.object==m->object) {
            struct gui_message merged=*m;
            for (unsigned int i=2;i<4;++i) {
                int64_t delta=(int64_t)p->message.data[i]+m->data[i];merged.data[i]=delta>INT32_MAX ? INT32_MAX:delta<INT32_MIN ? INT32_MIN:(int32_t)delta;
            }
            merged.data[5]|=p->message.data[5];
            *p=(struct gui_packet){sender,++b->sequence,now,merged};return true;
        }
    }
    if (q->count==GUI_IPC_CAPACITY) return false;
    q->items[(q->head+q->count++)%GUI_IPC_CAPACITY]=(struct gui_packet){sender,++b->sequence,now,*m};return true;
}
int64_t gui_core_surface_room(struct gui_broker *b,uint64_t owner,uint64_t id) {
    struct gui_window *w=window(b,id);struct gui_endpoint *e=w ? endpoint(b,w->endpoint):NULL;
    if (!b->server) return -USER_ENOTCONN;
    if (!e || e->owner!=owner) return -USER_EACCES;
    return b->notices.count==GUI_IPC_CAPACITY || b->notices.lost ? -USER_EAGAIN:0;
}
int64_t gui_core_surface_event(struct gui_broker *b,uint64_t owner,uint64_t id,uint64_t handle,uint64_t generation,uint32_t width,uint32_t height,uint64_t now) {
    int64_t result=gui_core_surface_room(b,owner,id);if (result) return result;
    struct gui_message m=gui_message_new(GUI_EVENT_SURFACE,b->epoch,id);
    m.data[0]=(int32_t)(uint32_t)handle;m.data[1]=(int32_t)(uint32_t)(handle>>32);m.data[2]=(int32_t)(uint32_t)generation;m.data[3]=(int32_t)(uint32_t)(generation>>32);m.data[4]=(int32_t)width;m.data[5]=(int32_t)height;
    return push(b,&b->notices,0,&m,now,false) ? 0:-USER_EAGAIN;
}
static int64_t control(struct gui_broker *b,uint64_t actor,const struct gui_message *m,uint64_t now) {
    if (actor!=b->server) return -USER_EACCES;
    if (!m || m->major || m->minor!=1 || m->bytes!=64 || m->reserved || m->epoch!=b->epoch || m->flags || !m->request_id) return -USER_EINVAL;
    if (m->opcode==GUI_SERVER_CAPTURE) {
        if (m->object || (m->data[0]!=0 && m->data[0]!=1) || !zeros(m,1)) return -USER_EINVAL;
        b->capture_input=m->data[0]!=0;b->route_available=false;memset(&b->input,0,sizeof b->input);return 0;
    }
    struct gui_endpoint *e=endpoint(b,m->object);
    if (m->opcode==GUI_SERVER_IDENTIFY || m->opcode==GUI_SERVER_CAPACITY) {
        if (!zeros(m,0)) return -USER_EINVAL;
        if (!e) return -USER_EACCES;
        return m->opcode==GUI_SERVER_IDENTIFY ? (int64_t)e->owner:(int64_t)(GUI_IPC_CAPACITY-e->events.count);
    }
    if (m->opcode==GUI_SERVER_ALLOCATE) {
        if (!e) return -USER_EACCES;
        if (!dimensions(m)) return -USER_EINVAL;
        struct gui_message created=gui_message_new(GUI_EVENT_CREATED,b->epoch,0);created.data[0]=m->data[0];created.data[1]=m->data[1];
        uint64_t serial=b->serial;int64_t result=gui_core_send(b,actor,e->handle,&created,now);return result ? result:(int64_t)(serial+1);
    }
    if (m->opcode==GUI_SERVER_ROUTE) {
        if (!zeros(m,2)) return -USER_EINVAL;
        uint64_t token=(uint32_t)m->data[0]|(uint64_t)(uint32_t)m->data[1]<<32;
        struct gui_window *w=window(b,m->object);
        if (!b->capture_input || !b->route_available || token!=b->route.sequence || !w || b->focus!=w->handle) return -USER_EACCES;
        e=endpoint(b,w->endpoint);if (!e) return -USER_EACCES;
        struct gui_message event=b->route.message;event.object=w->handle;b->route_available=false;
        if (!push(b,&e->events,0,&event,b->route.timestamp_ns,event.opcode==GUI_EVENT_MOVE)) {
            if (e->events.lost!=UINT64_MAX) ++e->events.lost;
            e->events.before_loss=e->events.count;return -USER_EAGAIN;
        }
        return 0;
    }
    return -USER_EINVAL;
}
int64_t gui_core_send(struct gui_broker *b,uint64_t actor,uint64_t handle,const struct gui_message *m,uint64_t now) {
    if (!b->server) return -USER_ENOTCONN;
    if (handle==b->server_handle) return control(b,actor,m,now);
    struct gui_endpoint *e=endpoint(b,handle);
    if (!e || (actor!=e->owner && actor!=b->server)) return -USER_EACCES;
    if (!valid(m,b->epoch)) return -USER_EINVAL;
    struct gui_window *w=window(b,m->object);
    if (actor!=b->server) {
        if (m->flags!=GUI_MESSAGE_REQUEST) return -USER_EACCES;
        if (m->opcode==GUI_REQUEST_CREATE ? m->object!=0:(!w || w->endpoint!=handle)) return -USER_EACCES;
        if (m->request_id<=e->last_request) return -USER_EINVAL;
        if (!push(b,&e->requests,handle,m,now,false)) return -USER_EAGAIN;
        e->last_request=m->request_id;return 0;
    }
    if (m->flags!=GUI_MESSAGE_EVENT) return -USER_EACCES;
    struct gui_message event=*m;
    if (m->opcode==GUI_EVENT_CREATED) {
        if (m->object || b->serial>=INT64_MAX) return -USER_EINVAL;
        size_t owned=0;struct gui_window *free=NULL;
        for (size_t i=0;i<GUI_IPC_WINDOWS;++i) { if (b->windows[i].endpoint==handle) ++owned;if (!b->windows[i].handle) free=&b->windows[i]; }
        if (!free || owned>=4) return -USER_ENOSPC;
        if (e->events.count==GUI_IPC_CAPACITY) return -USER_EAGAIN;
        free->handle=identifier(b);free->endpoint=handle;event.object=free->handle;
    } else {
        if (!w || w->endpoint!=handle) return -USER_EACCES;
        if (e->events.count==GUI_IPC_CAPACITY) return -USER_EAGAIN;
        if (m->opcode==GUI_EVENT_FOCUS) {
            if (m->data[0] && b->focus && b->focus!=w->handle) return -USER_EBUSY;
            if (!m->data[0] && b->focus!=w->handle) return -USER_EINVAL;
            b->focus=m->data[0] ? w->handle:0;
        }
        if (m->opcode==GUI_EVENT_CLOSED) { if (b->focus==w->handle) b->focus=0;*w=(struct gui_window){0}; }
    }
    return push(b,&e->events,b->server_handle,&event,now,false) ? 0:-USER_EAGAIN;
}
static bool pop(struct gui_queue *q,struct gui_packet *out) {
    if (!q->count) return false;
    *out=q->items[q->head];memset(&q->items[q->head],0,sizeof q->items[q->head]);
    q->head=(q->head+1)%GUI_IPC_CAPACITY;--q->count;return true;
}
static bool notice(struct gui_broker *b,struct gui_packet *out) {
    if (b->notices.lost) {
        struct gui_message m=gui_message_new(GUI_EVENT_LOST,b->epoch,0);
        m.data[0]=b->notices.lost>INT32_MAX ? INT32_MAX:(int32_t)b->notices.lost;m.data[1]=1;
        *out=(struct gui_packet){0,0,0,m};b->notices.lost=0;return true;
    }
    return pop(&b->notices,out);
}
static bool input_take(struct gui_broker *b,struct gui_packet *out) {
    if (b->input.lost && !b->input.before_loss) {
        struct gui_message m=gui_message_new(GUI_EVENT_LOST,b->epoch,0);m.data[0]=b->input.lost>INT32_MAX ? INT32_MAX:(int32_t)b->input.lost;
        *out=(struct gui_packet){0,0,0,m};b->input.lost=0;return true;
    }
    if (!pop(&b->input,out)) return false;
    if (b->input.before_loss) --b->input.before_loss;
    b->route=*out;b->route_available=true;return true;
}
int64_t gui_core_receive(struct gui_broker *b,uint64_t actor,uint64_t handle,struct gui_packet *out) {
    if (!out) return -USER_EINVAL;
    if (!b->server) return -USER_ENOTCONN;
    if (!gui_core_access(b,actor,handle)) return -USER_EACCES;
    if (actor==b->server) {
        b->route_available=false;
        if (b->next_input && input_take(b,out)) { b->next_input=false;return 0; }
        b->next_input=true;
        if (b->next_notice && notice(b,out)) { b->next_notice=false;return 0; }
        for (unsigned int i=0;i<GUI_IPC_CLIENTS;++i) {
            unsigned int n=(b->next_client+i)%GUI_IPC_CLIENTS;
            if (pop(&b->clients[n].requests,out)) { b->next_client=(n+1)%GUI_IPC_CLIENTS;b->next_notice=true;return 0; }
        }
        if (notice(b,out)) { b->next_notice=false;return 0; }
        if (input_take(b,out)) { b->next_input=false;return 0; }
    } else {
        struct gui_endpoint *e=endpoint(b,handle);
        if (e->events.lost && !e->events.before_loss) {
            struct gui_message m=gui_message_new(GUI_EVENT_LOST,b->epoch,0);
            m.data[0]=e->events.lost>INT32_MAX ? INT32_MAX:(int32_t)e->events.lost;
            *out=(struct gui_packet){0,++b->sequence,0,m};e->events.lost=0;return 0;
        }
        if (pop(&e->events,out)) { if (e->events.before_loss) --e->events.before_loss;return 0; }
    }
    return -USER_EAGAIN;
}
void gui_core_reap(struct gui_broker *b,uint64_t owner) {
    if (b->server==owner) { disconnect(b);return; }
    for (size_t i=0;i<GUI_IPC_CLIENTS;++i) if (b->clients[i].owner==owner) {
        uint64_t handle=b->clients[i].handle;
        for (size_t j=0;j<GUI_IPC_WINDOWS;++j) if (b->windows[j].endpoint==handle) {
            if (b->focus==b->windows[j].handle) b->focus=0;
            b->windows[j]=(struct gui_window){0};
        }
        struct gui_message gone=gui_message_new(GUI_EVENT_DISCONNECTED,b->epoch,handle);
        if (!push(b,&b->notices,0,&gone,0,false) && b->notices.lost!=UINT64_MAX) ++b->notices.lost;
        memset(&b->clients[i],0,sizeof b->clients[i]);
    }
}
int64_t gui_core_close(struct gui_broker *b,uint64_t actor,uint64_t handle) {
    if (!gui_core_access(b,actor,handle)) return -USER_EACCES;
    gui_core_reap(b,actor);return 0;
}
bool gui_core_input(struct gui_broker *b,const struct gui_message *input,uint64_t now) {
    if (b->capture_input && b->server) {
        struct gui_message m=*input;m.epoch=b->epoch;m.object=0;
        if (!push(b,&b->input,0,&m,now,m.opcode==GUI_EVENT_MOVE)) {
            if (b->input.lost!=UINT64_MAX) ++b->input.lost;
            b->input.before_loss=b->input.count;
            for (size_t i=0;i<GUI_IPC_CLIENTS;++i) if (b->clients[i].owner) {
                struct gui_queue *q=&b->clients[i].events;if (q->lost!=UINT64_MAX) ++q->lost;q->before_loss=q->count;
            }
        }
        return true;
    }
    struct gui_window *w=window(b,b->focus);if (!w) return false;
    struct gui_endpoint *e=endpoint(b,w->endpoint);if (!e) return false;
    struct gui_message m=*input;m.epoch=b->epoch;m.object=w->handle;
    if (!push(b,&e->events,0,&m,now,m.opcode==GUI_EVENT_MOVE)) {
        if (e->events.lost!=UINT64_MAX) ++e->events.lost;
        /* Deliver loss after events preceding the last drop, before newer
         * accepted transitions. Clearing held input before old key-downs
         * would recreate stuck keys. Never discard lifecycle events. */
        e->events.before_loss=e->events.count;
    }
    return true;
}
