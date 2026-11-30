#include <window_ipc.h>
#include <gui_ipc_core.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static struct gui_broker broker;
static struct wm_service service;
static uint8_t pixels[640*480*4+2];
static int64_t send(void *context,uint64_t endpoint,const struct gui_message *m) { (void)context;return gui_core_send(&broker,1,endpoint,m,5); }
static struct gui_message request(uint16_t opcode,uint64_t id,uint64_t object) {
    struct gui_message m=gui_message_new(opcode,broker.epoch,object);m.request_id=id;return m;
}
static void client_request(uint64_t pid,uint64_t ep,struct gui_message *m) {
    assert(!gui_core_send(&broker,pid,ep,m,0));struct gui_packet p;assert(!gui_core_receive(&broker,1,broker.server_handle,&p));assert(!wm_service_packet(&service,&p));
}
static void drain(uint64_t pid,uint64_t ep) { struct gui_packet p;while (!gui_core_receive(&broker,pid,ep,&p)) {} }
static void invariant(const struct window_manager *m) {
    bool seen[WM_MAX]={0};assert(m->count<=WM_MAX);
    for (unsigned int i=0;i<m->count;++i) { unsigned int n=m->z[i];assert(n<WM_MAX && !seen[n] && m->windows[n].id);seen[n]=true; }
    for (unsigned int i=0;i<WM_MAX;++i) if (m->windows[i].id) {
        struct gfx_rect r=m->windows[i].rect;assert(r.x>=m->workarea.x && r.y>=m->workarea.y && r.width>=WM_MIN_WIDTH && r.height>=WM_MIN_HEIGHT);
        assert((int64_t)r.x+r.width<=(int64_t)m->workarea.x+m->workarea.width && (int64_t)r.y+r.height<=(int64_t)m->workarea.y+m->workarea.height);
    }
    if (m->focus) assert(wm_find(m,m->focus) && wm_find(m,m->focus)->state!=WM_MINIMIZED);
}
int main(void) {
    struct window_manager m;assert(wm_init(&m,(struct gfx_rect){0,24,640,408}));
    assert(wm_create(&m,1,10,100,(struct gfx_rect){10,40,240,160},GFX_ICON_TERMINAL,"ação",6));
    assert(wm_create(&m,2,20,200,(struct gfx_rect){40,64,240,160},GFX_ICON_FOLDER,"Files",5));
    struct window_manager saved=m;assert(!wm_apply(&m,20,1,WM_CLOSE,0,0) && !memcmp(&saved,&m,sizeof m));
    assert(!wm_set_title(&m,20,1,"wrong",5) && !wm_set_title(&m,10,1,"\xc0\x80",2));
    assert(wm_hit_test(&m,50,100).id==2 && wm_hit_test(&m,40,64).id==1);
    assert(wm_apply(&m,10,1,WM_FOCUS,0,0) && wm_hit_test(&m,50,100).id==1);
    assert(wm_pointer(&m,110,54,1));assert(wm_pointer(&m,210,114,1));assert(wm_pointer(&m,210,114,0));
    assert(wm_find(&m,1)->rect.x==110 && wm_find(&m,1)->rect.y==100);
    assert(wm_apply(&m,10,1,WM_MAXIMIZE,0,0) && wm_find(&m,1)->rect.width==640);
    assert(wm_apply(&m,10,1,WM_MINIMIZE,0,0) && m.focus==2);
    assert(wm_apply(&m,10,1,WM_RESTORE,0,0) && wm_find(&m,1)->state==WM_MAXIMIZED);
    assert(wm_apply(&m,10,1,WM_RESTORE,0,0) && wm_find(&m,1)->rect.x==110 && wm_find(&m,1)->rect.width==240);
    /* Maximize button must also restore an already maximized window. */
    assert(wm_apply(&m,10,1,WM_MAXIMIZE,0,0));assert(wm_pointer(&m,62,38,1) && wm_pointer(&m,62,38,0));assert(wm_find(&m,1)->state==WM_NORMAL);
    assert(wm_pointer(&m,346,256,1));assert(wm_pointer(&m,INT32_MIN,INT32_MIN,1));assert(wm_pointer(&m,INT32_MIN,INT32_MIN,0));
    assert(wm_find(&m,1)->rect.width==WM_MIN_WIDTH && wm_find(&m,1)->rect.height==WM_MIN_HEIGHT);
    const unsigned int edges[]={WM_LEFT,WM_RIGHT,WM_TOP,WM_BOTTOM,WM_LEFT|WM_TOP,WM_RIGHT|WM_TOP,WM_LEFT|WM_BOTTOM,WM_RIGHT|WM_BOTTOM};
    for (unsigned int i=0;i<8;++i) {
        struct window_manager resize;assert(wm_init(&resize,(struct gfx_rect){0,0,640,432}));
        assert(wm_create(&resize,1,10,100,(struct gfx_rect){100,100,300,200},GFX_ICON_FILE,"Resize",6));
        int32_t x=(edges[i]&WM_LEFT) ? 103:(edges[i]&WM_RIGHT) ? 396:250;
        int32_t y=(edges[i]&WM_TOP) ? 103:(edges[i]&WM_BOTTOM) ? 296:200;
        assert(wm_hit_test(&resize,x,y).edges==edges[i]);assert(wm_pointer(&resize,x,y,1));assert(wm_pointer(&resize,x+10,y+10,1));assert(wm_pointer(&resize,x+10,y+10,0));
        struct gfx_rect r=wm_find(&resize,1)->rect;
        assert(r.x==((edges[i]&WM_LEFT) ? 110:100) && r.y==((edges[i]&WM_TOP) ? 110:100));
        assert(r.width==(uint32_t)(300+((edges[i]&WM_RIGHT) ? 10:0)-((edges[i]&WM_LEFT) ? 10:0)));
        assert(r.height==(uint32_t)(200+((edges[i]&WM_BOTTOM) ? 10:0)-((edges[i]&WM_TOP) ? 10:0)));invariant(&resize);
    }
    struct wm_dock_entry entries[8];assert(wm_dock_entries(&m,entries,8)==2);
    uint32_t random=123;for (unsigned int i=0;i<5000;++i) {
        random=random*1664525+1013904223;int32_t x=(int32_t)random;random=random*1664525+1013904223;int32_t y=(int32_t)random;
        const struct wm_window *w=wm_find(&m,1);assert(w && wm_pointer(&m,w->rect.x+110,w->rect.y+14,1));
        assert(wm_pointer(&m,x,y,1) && wm_pointer(&m,x,y,0));invariant(&m);
    }
    wm_cancel_pointer(&m);assert(wm_apply(&m,10,1,WM_MOVE,0,30));
    pixels[0]=pixels[sizeof pixels-1]=0xa5;struct gfx_surface surface={pixels+1,sizeof pixels-2,640,480,2560,GFX_XRGB8888};struct gfx_context canvas;assert(gfx_context_init(&canvas,&surface));assert(gfx_clear(&canvas,0xff010203));
    assert(wm_paint(&m,&canvas));uint32_t color;assert(gfx_get_pixel(&surface,1,31,&color) && color==0xff010203);assert(pixels[0]==0xa5 && pixels[sizeof pixels-1]==0xa5);
    wm_reap(&m,10);assert(!wm_find(&m,1) && m.count==1 && m.focus==2);wm_reap(&m,20);assert(!m.count && !m.focus);
    for (unsigned int i=1;i<=4;++i) assert(wm_create(&m,i,10,100,(struct gfx_rect){INT32_MAX,INT32_MIN,1,1},GFX_ICON_FILE,"A",1));
    assert(!wm_create(&m,9,10,100,(struct gfx_rect){0,0,200,100},GFX_ICON_FILE,"A",1));
    for (unsigned int i=5;i<=8;++i) assert(wm_create(&m,i,20,200,(struct gfx_rect){0,0,200,100},GFX_ICON_FILE,"B",1));
    assert(!wm_create(&m,9,30,300,(struct gfx_rect){0,0,200,100},GFX_ICON_FILE,"C",1));invariant(&m);
    wm_reap(&m,10);wm_reap(&m,20);assert(!m.count);
    assert(wm_create(&m,10,10,100,(struct gfx_rect){10,40,240,160},GFX_ICON_FILE,"A",1));assert(wm_pointer(&m,110,54,1) && m.capture==10);wm_reap(&m,10);assert(!m.capture && !m.focus && !m.count && m.resync);
    assert(wm_pointer(&m,0,0,1) && m.resync);assert(wm_pointer(&m,0,0,0) && !m.resync);
    assert(!gui_core_start(&broker,1));uint64_t a=(uint64_t)gui_core_open(&broker,2),b=(uint64_t)gui_core_open(&broker,3);
    assert(wm_service_init(&service,(struct gui_connection){broker.server_handle,broker.epoch},(struct gfx_rect){0,0,640,432},send,NULL));
    struct gui_message req=request(GUI_REQUEST_CREATE,1,0);req.data[0]=240;req.data[1]=160;client_request(2,a,&req);
    uint64_t wa=service.manager.focus;assert(wm_find(&service.manager,wa)->pid==2);drain(2,a);
    req=request(GUI_REQUEST_CREATE,1,0);req.data[0]=240;req.data[1]=160;client_request(3,b,&req);uint64_t wb=service.manager.focus;drain(2,a);drain(3,b);
    req=request(GUI_REQUEST_TITLE_CHUNK,2,wa);req.data[1]=6;memcpy(&req.data[2],"ação",6);client_request(2,a,&req);
    req=request(GUI_REQUEST_TITLE_CHUNK,3,wa);req.data[0]=6;client_request(2,a,&req);assert(!strcmp(wm_find(&service.manager,wa)->title,"ação"));
    struct gui_message raw=gui_message_new(GUI_EVENT_BUTTON,0,0);raw.data[0]=30;raw.data[1]=100;raw.data[2]=1;raw.data[3]=1;assert(gui_core_input(&broker,&raw,4));
    struct gui_packet packet;assert(!gui_core_receive(&broker,1,broker.server_handle,&packet));uint64_t token=packet.sequence;assert(!wm_service_packet(&service,&packet));assert(service.manager.focus==wa && broker.focus==wa);
    drain(2,a);drain(3,b);
    struct gui_message route=request(GUI_SERVER_ROUTE,1,wa);route.data[0]=(int32_t)(uint32_t)token;route.data[1]=(int32_t)(uint32_t)(token>>32);assert(gui_core_send(&broker,1,broker.server_handle,&route,0)==-USER_EACCES);
    assert(gui_core_send(&broker,2,broker.server_handle,&route,0)==-USER_EACCES);
    for (unsigned int i=0;i<64;++i) { struct gui_message event=gui_message_new(GUI_EVENT_RESIZED,broker.epoch,wa);event.data[0]=240;event.data[1]=160;assert(!gui_core_send(&broker,1,a,&event,0)); }
    saved=service.manager;assert(wm_service_action(&service,a,wa,WM_MINIMIZE,0,0)==-USER_EAGAIN && !memcmp(&saved,&service.manager,sizeof saved));drain(2,a);
    gui_core_reap(&broker,2);assert(!gui_core_receive(&broker,1,broker.server_handle,&packet) && packet.message.opcode==GUI_EVENT_DISCONNECTED);assert(!wm_service_packet(&service,&packet));assert(!wm_find(&service.manager,wa) && wm_find(&service.manager,wb));
    raw=gui_message_new(GUI_EVENT_KEY,0,0);for (unsigned int i=0;i<80;++i) assert(gui_core_input(&broker,&raw,0));
    for (unsigned int i=0;i<64;++i) assert(!gui_core_receive(&broker,1,broker.server_handle,&packet) && packet.message.opcode==GUI_EVENT_KEY);
    assert(!gui_core_receive(&broker,1,broker.server_handle,&packet) && packet.message.opcode==GUI_EVENT_LOST && packet.message.data[0]==16 && packet.message.data[1]==0);
    assert(!wm_service_packet(&service,&packet) && service.manager.resync);
    broker.notices.lost=1;assert(!gui_core_receive(&broker,1,broker.server_handle,&packet) && packet.message.opcode==GUI_EVENT_LOST && packet.message.data[1]==1);
    assert(wm_service_packet(&service,&packet)==-USER_ENOTCONN && !service.manager.count && !service.manager.capture);
    puts("OK: window ownership, title UTF-8, round hit testing, Z/focus, drag/resize/extremes, max/min/restore/buttons, Dock IDs, 5000 gestures, pixels/guards, IPC capture/one-use routing/backpressure and process cleanup.");
}
