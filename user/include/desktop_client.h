#ifndef NEXUS_DESKTOP_CLIENT_H
#define NEXUS_DESKTOP_CLIENT_H
#include <libgui.h>
#include <desktop_abi.h>
#include <desktop.h>
#include <elf_runtime.h>
#include <gui_ipc.h>
#include <runtime.h>
static struct lg_app app;
#ifdef DESKTOP_APPEARANCE
static uint8_t pixels[448*16*4];
static struct lg_stripes stripes;
static bool appearance_paint(const struct lg_app *,struct gfx_context *,uint32_t);
#else
static uint8_t pixels[216*136*4];
#endif
static uint32_t locale;
static bool awaiting_apply;static struct gui_message pending_apply;
static inline int64_t desktop_apply(const struct gui_message *m) { int64_t r=gui_send(app.connection.handle,m);if(!r){pending_apply=*m;awaiting_apply=true;}return r; }
static inline bool initialize(const uint64_t *stack,const char *name) {
    if(!elf_start_valid(stack,name))return false;
#ifdef DESKTOP_APPEARANCE
    if(!lg_init_stripes(&app,LG_API_VERSION,sizeof app,lg_native_transport(),NULL,pixels,sizeof pixels,448,400,&stripes,appearance_paint))return false;
#else
    if(!lg_init(&app,LG_API_VERSION,sizeof app,lg_native_transport(),NULL,pixels,sizeof pixels,216,136))return false;
#endif
    struct lg_theme t=lg_theme_dark();t.accent=DESK_ACCENT;t.focus=DESK_TEXT;return lg_set_theme(&app,&t);
}
static inline bool add(uint32_t id,enum lg_kind kind,int x,int y,unsigned int w,unsigned int h,const char *s) { return lg_add(&app,id,kind,(struct gfx_rect){x,y,w,h},s); }
static inline int64_t desktop_query(void) { struct gui_message m={.minor=1,.opcode=GUI_REQUEST_DESKTOP,.bytes=64,.request_id=++app.sequence,.epoch=app.connection.epoch,.object=app.window};return gui_send(app.connection.handle,&m); }
static inline void numeric(uint32_t id,const char *prefix,uint32_t value,const char *suffix) {
    char s[LG_TEXT],digits[11];size_t n=strlen(prefix);if(n>80)return;memcpy(s,prefix,n);unsigned int z=0;do{digits[z++]=(char)('0'+value%10);value/=10;}while(value);
    while(z)s[n++]=digits[--z];
    size_t tail=strlen(suffix);if(tail>=LG_TEXT-n)return;memcpy(s+n,suffix,tail+1);
    const struct lg_widget *w=lg_get(&app,id);if(w && strcmp(w->text,s))(void)lg_text(&app,id,s);
}
static inline bool desktop_reply(const struct gui_packet *p) {
    const struct gui_message *m=&p->message;return m->opcode==GUI_EVENT_DESKTOP && p->sender==app.server && m->major==0 && m->minor==1 && m->flags==GUI_MESSAGE_EVENT && m->bytes==64 && !m->reserved && !m->request_id && m->epoch==app.connection.epoch && m->object==app.window;
}
static inline int run(void (*on_reply)(const struct gui_message *),void (*on_action)(const struct lg_event *),bool refresh) {
    bool query=true,query_pending=false;uint64_t next_query=0;
    while(!app.closed) {
        uint64_t now=(uint64_t)nexus_syscall3(USER_SYSCALL_TICKS,0,0,0);
        if(refresh && !query_pending && now>=next_query)query=true;
        if(query) { int64_t r=desktop_query();if(!r){query=false;query_pending=true;next_query=now+100;}else if(r!=-USER_EAGAIN)break; }
        int64_t r=lg_present(&app);if(r==-USER_EACCES || r==-USER_ENOTCONN)break;
        if(r<0 && r!=-USER_EBUSY && r!=-USER_EAGAIN) { (void)lg_shutdown(&app);return 31; }
        bool pending=app.publishing || (app.dirty && !app.hidden);struct gui_packet p;
        r=gui_receive(app.connection.handle,&p,pending || query ? 20:refresh || awaiting_apply || query_pending ? 1000:GUI_IPC_WAIT_FOREVER);
        if(r==-USER_ETIMEDOUT || r==-USER_EAGAIN) { if(query_pending && !pending && now>=next_query+400){query=true;query_pending=false;}if(awaiting_apply && !pending) { pending_apply.request_id=++app.sequence;int64_t sent=gui_send(app.connection.handle,&pending_apply);if(sent && sent!=-USER_EAGAIN)break; }continue; }
        if(r==-USER_ENOTCONN)break;
        if(r){(void)lg_shutdown(&app);return 32;}
        if(p.message.opcode==GUI_EVENT_DESKTOP) { if(!desktop_reply(&p)){(void)lg_shutdown(&app);return 33;}if(p.message.data[0]==DESKTOP_RESULT)awaiting_apply=false;if(p.message.data[0]==DESKTOP_CLOCK)query_pending=false;on_reply(&p.message); }
        else { struct lg_event e;r=lg_process(&app,&p,&e);if(r==-USER_ENOTCONN)break;if(r){(void)lg_shutdown(&app);return 34;}on_action(&e); }
    }
    return lg_shutdown(&app) ? 35:0;
}
#endif
