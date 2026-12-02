#include <window_ipc.h>
#include <syscall_abi.h>
#include <runtime.h>
static struct gui_message message(struct wm_service *s,uint16_t op,uint64_t object) {
    return (struct gui_message){.minor=1,.opcode=op,.flags=op>=256 ? GUI_MESSAGE_EVENT:0,.bytes=64,.request_id=op<256 ? 1:0,.epoch=s->server.epoch,.object=object};
}
static int64_t control(struct wm_service *s,uint16_t op,uint64_t object) { struct gui_message m=message(s,op,object);return s->send(s->context,s->server.handle,&m); }
struct delivery { uint64_t endpoint;struct gui_message message; };
static size_t changes(struct wm_service *s,const struct window_manager *before,const struct window_manager *after,struct delivery *out,uint64_t reaped) {
    size_t n=0;const struct wm_window *old=wm_find(before,before->focus),*now=wm_find(after,after->focus);
    if (before->focus!=after->focus && old && old->endpoint!=reaped) { out[n]=(struct delivery){old->endpoint,message(s,GUI_EVENT_FOCUS,old->id)};++n; }
    for (unsigned int i=0;i<WM_MAX;++i) {
        const struct wm_window *a=&before->windows[i];if (!a->id || a->endpoint==reaped) continue;
        const struct wm_window *b=wm_find(after,a->id);
        if (!b) { out[n++]=(struct delivery){a->endpoint,message(s,GUI_EVENT_CLOSED,a->id)};continue; }
        if (a->rect.width!=b->rect.width || a->rect.height!=b->rect.height) {
            out[n]=(struct delivery){a->endpoint,message(s,GUI_EVENT_RESIZED,a->id)};out[n].message.data[0]=(int32_t)b->rect.width;out[n++].message.data[1]=(int32_t)b->rect.height;
        }
        if (a->rect.x!=b->rect.x || a->rect.y!=b->rect.y) {
            out[n]=(struct delivery){a->endpoint,message(s,GUI_EVENT_MOVED,a->id)};out[n].message.data[0]=b->rect.x;out[n++].message.data[1]=b->rect.y;
        }
        if (a->state!=b->state) {
            uint16_t op=b->state==WM_MINIMIZED ? GUI_EVENT_MINIMIZED:a->state==WM_MINIMIZED ? GUI_EVENT_RESTORED:b->state==WM_MAXIMIZED ? GUI_EVENT_MAXIMIZED:GUI_EVENT_RESTORED;
            out[n++]=(struct delivery){a->endpoint,message(s,op,a->id)};
        }
    }
    if (before->focus!=after->focus && now) { out[n]=(struct delivery){now->endpoint,message(s,GUI_EVENT_FOCUS,now->id)};out[n++].message.data[0]=1; }
    for (unsigned int i=0;i<WM_MAX;++i) {
        const struct wm_window *w=&after->windows[i];if (!w->id || wm_find(before,w->id)) continue;
        out[n]=(struct delivery){w->endpoint,message(s,GUI_EVENT_MOVED,w->id)};out[n].message.data[0]=w->rect.x;out[n++].message.data[1]=w->rect.y;
    }
    return n;
}
static int64_t deliver(struct wm_service *s,const struct window_manager *trial,uint64_t reaped) {
    struct delivery out[WM_MAX*4+2];size_t count=changes(s,&s->manager,trial,out,reaped);
    for (size_t i=0;i<count;++i) {
        size_t need=0;for (size_t j=0;j<count;++j) if (out[j].endpoint==out[i].endpoint) ++need;
        int64_t available=control(s,GUI_SERVER_CAPACITY,out[i].endpoint);
        if (available<0) return available;
        if ((uint64_t)available<need) return -USER_EAGAIN;
    }
    for (size_t i=0;i<count;++i) { int64_t result=s->send(s->context,out[i].endpoint,&out[i].message);if (result) return result; }
    s->manager=*trial;return 0;
}
bool wm_service_init(struct wm_service *s,struct gui_connection server,struct gfx_rect area,wm_send_fn send,void *context) {
    if (!s || !server.handle || !server.epoch || !send) return false;
    *s=(struct wm_service){.server=server,.send=send,.context=context};
    if (!wm_init(&s->manager,area)) return false;
    struct gui_message m=message(s,GUI_SERVER_CAPTURE,0);m.data[0]=1;return !send(context,server.handle,&m);
}
int64_t wm_service_action(struct wm_service *s,uint64_t actor,uint64_t id,enum wm_action action,int32_t a,int32_t b) {
    if (!s) return -USER_EINVAL;
    struct window_manager trial=s->manager;if (!wm_apply(&trial,actor,id,action,a,b)) return -USER_EACCES;
    return deliver(s,&trial,0);
}
int64_t wm_service_pointer(struct wm_service *s,int32_t x,int32_t y,uint8_t buttons,bool *consumed) {
    if (!s || !consumed || (buttons&~7u)) return -USER_EINVAL;
    struct window_manager trial=s->manager;*consumed=wm_pointer(&trial,x,y,buttons);return deliver(s,&trial,0);
}
int64_t wm_service_packet(struct wm_service *s,const struct gui_packet *p) {
    if (!s || !p || p->message.epoch!=s->server.epoch) return -USER_EINVAL;
    const struct gui_message *m=&p->message;
    if (!p->sender) {
        if (m->opcode==GUI_EVENT_DISCONNECTED) {
            struct window_manager trial=s->manager;wm_reap(&trial,m->object);
            int64_t result=deliver(s,&trial,m->object);
            if (result) { s->manager=trial;s->manager.focus=0;wm_cancel_pointer(&s->manager); }
            for (size_t i=0;i<WM_MAX;++i) if (!s->manager.windows[i].id) { memset(s->titles[i],0,sizeof s->titles[i]);s->title_bytes[i]=0; }
            return result;
        }
        if (m->opcode==GUI_EVENT_LOST) {
            if (m->data[1]) { struct gfx_rect area=s->manager.workarea;(void)wm_init(&s->manager,area);memset(s->titles,0,sizeof s->titles);memset(s->title_bytes,0,sizeof s->title_bytes);return -USER_ENOTCONN; }
            wm_cancel_pointer(&s->manager);s->manager.resync=true;return 0;
        }
        if (m->opcode<GUI_EVENT_KEY || m->opcode>GUI_EVENT_SCROLL) return -USER_EINVAL;
        if (m->opcode!=GUI_EVENT_KEY && (m->data[5]&7)) {
            wm_cancel_pointer(&s->manager);s->manager.resync=true;
        }
        bool consumed=false;
        if (m->opcode==GUI_EVENT_MOVE || m->opcode==GUI_EVENT_BUTTON) {
            uint8_t buttons=(uint8_t)m->data[m->opcode==GUI_EVENT_MOVE ? 4:2];
            int64_t result=wm_service_pointer(s,m->data[0],m->data[1],buttons,&consumed);if (result) return result;
        }
        if (!consumed && s->manager.focus) {
            struct gui_message route=message(s,GUI_SERVER_ROUTE,s->manager.focus);route.data[0]=(int32_t)(uint32_t)p->sequence;route.data[1]=(int32_t)(uint32_t)(p->sequence>>32);
            return s->send(s->context,s->server.handle,&route);
        }
        return 0;
    }
    if (m->opcode==GUI_REQUEST_CREATE) {
        int64_t pid=control(s,GUI_SERVER_IDENTIFY,p->sender);if (pid<=0) return -USER_EACCES;
        struct window_manager trial=s->manager;unsigned int offset=16+(trial.count%4)*24;
        if (!wm_create(&trial,UINT64_MAX,p->sender,(uint64_t)pid,(struct gfx_rect){trial.workarea.x+(int32_t)offset,trial.workarea.y+(int32_t)offset,(uint32_t)m->data[0],(uint32_t)m->data[1]},GFX_ICON_TERMINAL,"NexusOS",7)) return -USER_ENOSPC;
        const struct wm_window *old=wm_find(&s->manager,s->manager.focus);
        if (control(s,GUI_SERVER_CAPACITY,p->sender)<3 || (old && control(s,GUI_SERVER_CAPACITY,old->endpoint)<(old->endpoint==p->sender ? 4:1))) return -USER_EAGAIN;
        struct gui_message allocate=message(s,GUI_SERVER_ALLOCATE,p->sender);const struct wm_window *w=wm_find(&trial,UINT64_MAX);allocate.data[0]=(int32_t)w->rect.width;allocate.data[1]=(int32_t)w->rect.height;
        int64_t id=s->send(s->context,s->server.handle,&allocate);if (id<=0) return id;
        for (unsigned int i=0;i<WM_MAX;++i) if (trial.windows[i].id==UINT64_MAX) { trial.windows[i].id=(uint64_t)id;memset(s->titles[i],0,sizeof s->titles[i]);s->title_bytes[i]=0; }
        trial.focus=(uint64_t)id;return deliver(s,&trial,0);
    }
    const struct wm_window *w=wm_find(&s->manager,m->object);if (!w || w->endpoint!=p->sender) return -USER_EACCES;
    if (m->opcode==GUI_REQUEST_TITLE_CHUNK) {
        size_t slot=(size_t)(w-s->manager.windows),offset=(uint32_t)m->data[0],bytes=(uint32_t)m->data[1];
        if (offset>WM_TITLE_MAX || bytes>16 || offset+bytes>WM_TITLE_MAX) return -USER_EINVAL;
        if (bytes) {
            if (!offset) s->title_bytes[slot]=0;
            if (offset!=s->title_bytes[slot]) return -USER_EINVAL;
            memcpy(s->titles[slot]+offset,&m->data[2],bytes);s->title_bytes[slot]+=bytes;return 0;
        }
        if (offset!=s->title_bytes[slot] || !wm_set_title(&s->manager,p->sender,w->id,s->titles[slot],offset)) return -USER_EINVAL;
        s->title_bytes[slot]=0;return 0;
    }
    if (m->opcode==GUI_REQUEST_ICON) return wm_set_icon(&s->manager,p->sender,w->id,(enum gfx_icon)m->data[0]) ? 0:-USER_EINVAL;
    enum wm_action action;
    switch (m->opcode) {
    case GUI_REQUEST_CLOSE:action=WM_CLOSE;break;case GUI_REQUEST_RESIZE:action=WM_RESIZE;break;
    case GUI_REQUEST_MINIMIZE:action=WM_MINIMIZE;break;case GUI_REQUEST_MAXIMIZE:action=WM_MAXIMIZE;break;case GUI_REQUEST_RESTORE:action=WM_RESTORE;break;
    default:return -USER_EINVAL;
    }
    return wm_service_action(s,p->sender,w->id,action,m->data[0],m->data[1]);
}
