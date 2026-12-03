#include <libgui.h>
#include <syscall_abi.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { W=224,H=180,SIZE=W*H*4 };
static uint8_t guarded[SIZE+2],other_pixels[SIZE],back[SIZE];
static struct lg_app app,other;
struct fake { unsigned int received,sent,closed,destroyed,committed;int fail_send;bool fail_create,block_write,block_commit;size_t written;uint64_t generation; };
static struct fake mock;
static uint8_t stripe_guard[W*7*4+2];static struct lg_stripes stripes;
static bool stripe_paint(const struct lg_app *a,struct gfx_context *c,uint32_t y){
    const struct lg_widget *w=lg_get(a,1);assert(w);
    for(uint32_t row=0;row<c->surface.height;++row)assert(gfx_fill_rect(c,(struct gfx_rect){0,(int32_t)row,W,1},0xff000000u|((y+row)<<8)|(uint32_t)w->value));
    return true;
}
static struct gui_packet packet(uint16_t op) {
    return (struct gui_packet){.sender=((op>=GUI_EVENT_KEY && op<=GUI_EVENT_SCROLL) || op==GUI_EVENT_LOST) ? 0:1,.message={.minor=1,.opcode=op,.flags=GUI_MESSAGE_EVENT,.bytes=64,.epoch=9,.object=7}};
}
static int64_t open_io(void *ctx,struct gui_connection *c) { (void)ctx;*c=(struct gui_connection){5,9};return 0; }
static int64_t send_io(void *ctx,uint64_t handle,const struct gui_message *m) {
    struct fake *f=ctx;assert(handle==5 && m->epoch==9 && m->bytes==64 && m->request_id && !m->flags);
    ++f->sent;if (f->fail_send && f->sent==(unsigned int)f->fail_send) return -USER_EAGAIN;
    return 0;
}
static int64_t receive_io(void *ctx,uint64_t handle,struct gui_packet *p,uint64_t timeout) {
    struct fake *f=ctx;(void)timeout;assert(handle==5);
    if (f->received==0) { *p=packet(GUI_EVENT_CREATED);p->message.data[0]=W+2;p->message.data[1]=H+29; }
    else if (f->received==1) { *p=packet(GUI_EVENT_FOCUS);p->message.data[0]=1; }
    else if (f->received==2) { *p=packet(GUI_EVENT_MOVED);p->message.data[0]=10;p->message.data[1]=20; }
    else return -USER_ETIMEDOUT;
    ++f->received;return 0;
}
static int64_t close_io(void *ctx,uint64_t id) { assert(id==5);++((struct fake *)ctx)->closed;return 0; }
static int64_t create_io(void *ctx,uint64_t id,uint32_t w,uint32_t h) { struct fake *f=ctx;assert(id==7 && w==W && h==H);return f->fail_create ? -USER_ENOMEM:8; }
static int64_t write_io(void *ctx,uint64_t id,size_t at,const void *data,uint32_t n) {
    struct fake *f=ctx;assert(id==8 && at==f->written && n<=4096 && n && at+n<=SIZE);
    if (f->block_write) { f->block_write=false;return -USER_EAGAIN; }
    memcpy(back+at,data,n);f->written+=n;return 0;
}
static int64_t commit_io(void *ctx,uint64_t id) {
    struct fake *f=ctx;assert(id==8 && f->written==SIZE);++f->committed;
    if (f->block_commit) { f->block_commit=false;return -USER_EBUSY; }
    f->written=0;return (int64_t)++f->generation;
}
static int64_t destroy_io(void *ctx,uint64_t id) { assert(id==8);++((struct fake *)ctx)->destroyed;return 0; }
static struct lg_transport transport(void) { return (struct lg_transport){open_io,send_io,receive_io,close_io,create_io,write_io,commit_io,destroy_io}; }
static struct lg_event process(struct gui_packet p) { struct lg_event e;assert(!lg_process(&app,&p,&e));return e; }
static struct lg_event mouse(uint16_t op,int x,int y,int buttons) {
    struct gui_packet p=packet(op);p.message.data[0]=x+app.x+1;p.message.data[1]=y+app.y+28;p.message.data[op==GUI_EVENT_MOVE ? 4:2]=buttons;return process(p);
}
static struct lg_event click(int x,int y) { (void)mouse(GUI_EVENT_BUTTON,x,y,1);return mouse(GUI_EVENT_BUTTON,x,y,0); }
static struct lg_event key(uint32_t code,uint32_t cp,uint32_t mods) { struct gui_packet p=packet(GUI_EVENT_KEY);p.message.data[0]=(int32_t)code;p.message.data[1]=(int32_t)code;p.message.data[2]=(int32_t)mods;p.message.data[3]=(int32_t)cp;p.message.data[5]=1;return process(p); }
static uint32_t pixel(int x,int y) { uint32_t c;assert(gfx_get_pixel(&app.canvas,x,y,&c));return c; }
static bool custom(void *ctx,struct gfx_context *c) { assert(ctx==&mock);return gfx_put_pixel(c,0,0,0xff123456); }
static void publish(void) { int64_t r;unsigned int attempts=0;do { r=lg_present(&app);assert(++attempts<30); }while (r==-USER_EAGAIN || r==-USER_EBUSY);assert(r>0); }
static void init(void) { memset(&mock,0,sizeof mock);assert(lg_init(&app,LG_API_VERSION,sizeof app,transport(),&mock,guarded+1,SIZE,W,H));assert(!lg_open(&app,"Teste — C / UTF-8"));assert(app.window==7 && app.surface==8 && app.focused && app.origin && app.x==10 && app.y==20); }
int main(void) {
    guarded[0]=guarded[SIZE+1]=0xa5;
    assert(!lg_init(&app,0,sizeof app,transport(),&mock,guarded+1,SIZE,W,H));
    assert(!lg_init(&app,LG_API_VERSION,sizeof app-1,transport(),&mock,guarded+1,SIZE,W,H));
    assert(!lg_init(&app,LG_API_VERSION,sizeof app,transport(),&mock,guarded+1,SIZE-1,W,H));
    init();
    assert(lg_add(&app,10,LG_PANEL,(struct gfx_rect){0,0,W,H},""));
    assert(lg_add(&app,11,LG_LABEL,(struct gfx_rect){4,0,200,20},"Texto / Text"));
    assert(lg_add(&app,1,LG_BUTTON,(struct gfx_rect){12,26,70,24},"B"));
    assert(lg_add(&app,2,LG_TEXTBOX,(struct gfx_rect){90,26,120,24},""));
    assert(lg_add(&app,3,LG_CHECKBOX,(struct gfx_rect){12,56,170,20},"Marcar"));
    assert(lg_add(&app,4,LG_PROGRESS,(struct gfx_rect){12,82,160,10},""));
    assert(lg_add(&app,5,LG_SLIDER,(struct gfx_rect){12,98,160,10},""));
    assert(lg_add(&app,6,LG_SCROLLBAR,(struct gfx_rect){200,56,10,100},""));
    assert(lg_add(&app,7,LG_MENU,(struct gfx_rect){12,120,160,24},"Um\nDois\nTres"));
    assert(lg_add(&app,8,LG_DIALOG,(struct gfx_rect){20,30,180,130},"Dialogo\nTeste"));
    assert(!lg_add(&app,1,LG_BUTTON,(struct gfx_rect){0,0,20,20},"duplicate"));
    assert(!lg_add(&app,99,LG_LABEL,(struct gfx_rect){INT32_MIN,0,20,20},"bad"));
    assert(!lg_text(&app,2,"\xc0\xaf") && !lg_text(&app,2,"\n"));
    assert(!lg_value(&app,4,101,100) && !lg_value(&app,4,1,0));
    struct lg_theme t=lg_theme_dark();t.radius=17;assert(!lg_set_theme(&app,&t));t=lg_theme_dark();t.text=0x80ffffff;assert(!lg_set_theme(&app,&t));
    assert(lg_paint(&app));assert(pixel(16,30)==app.theme.normal);
    lg_on_draw(&app,custom,&mock);assert(lg_paint(&app) && pixel(0,0)==0xff123456);lg_on_draw(&app,NULL,NULL);
    (void)mouse(GUI_EVENT_MOVE,20,35,0);assert(lg_state(&app,1)==LG_HOVER && lg_paint(&app) && pixel(16,30)==app.theme.hover);
    (void)mouse(GUI_EVENT_BUTTON,20,35,1);assert(lg_state(&app,1)==LG_PRESSED && lg_paint(&app) && pixel(16,30)==app.theme.pressed);
    struct lg_event e=mouse(GUI_EVENT_BUTTON,20,35,0);assert(e.type==LG_ACTIVATE && e.widget==1);
    assert(lg_enable(&app,1,false) && lg_state(&app,1)==LG_DISABLED);assert(click(20,35).type==LG_NONE);assert(lg_paint(&app) && pixel(16,30)==app.theme.disabled);
    assert(lg_focus(&app,2));(void)key(0,0x61,0);(void)key(0,0x301,0);assert(!strcmp(lg_get(&app,2)->text,"a\xcc\x81"));
    (void)key(0xe,0,0);assert(!lg_get(&app,2)->text[0]);
    assert(lg_text(&app,2,"ação"));(void)key(0x147,0,0);(void)key(0x153,0,0);assert(!strcmp(lg_get(&app,2)->text,"ção"));
    (void)key(0x14f,0,0);(void)key(0x14b,0,0);(void)key(0x153,0,0);assert(!strcmp(lg_get(&app,2)->text,"çã"));
    assert(lg_focus(&app,0));(void)key(0xf,0,0);assert(app.focus==2);(void)key(0xf,0,0);assert(app.focus==3);(void)key(0xf,0,1);assert(app.focus==2);
    assert(lg_focus(&app,0));(void)key(0xf,0,1);assert(app.focus==7);
    e=click(20,65);assert(e.type==LG_CHANGE && e.widget==3 && e.value==1);
    (void)mouse(GUI_EVENT_BUTTON,30,103,1);e=mouse(GUI_EVENT_MOVE,10000,103,1);assert(e.type==LG_CHANGE && lg_get(&app,5)->value==100);(void)mouse(GUI_EVENT_BUTTON,180,103,0);
    assert(lg_focus(&app,6));e=key(0x150,0,0);assert(e.type==LG_NONE);e=key(0x148,0,0);assert(e.type==LG_CHANGE && e.value==1);
    struct gui_packet scroll=packet(GUI_EVENT_SCROLL);scroll.message.data[2]=INT32_MIN;e=process(scroll);assert(e.type==LG_CHANGE && e.value==100);
    assert(lg_focus(&app,7));(void)key(0x1c,'\n',0);assert(app.menu==7);e=click(20,90);assert(e.type==LG_CHANGE && e.value==1 && !app.menu);
    assert(lg_focus(&app,2) && lg_dialog(&app,8,true));(void)key(0xf,0,0);assert(app.focus==8);assert(!lg_focus(&app,3));e=key(1,0,0);assert(e.widget==8 && e.type==LG_ACTIVATE && !app.modal && app.focus==2);
    (void)mouse(GUI_EVENT_BUTTON,20,65,1);assert(app.capture==3);struct gui_packet lost=packet(GUI_EVENT_LOST);lost.message.object=0;e=process(lost);assert(e.type==LG_LOST && !app.capture && !app.buttons);
    struct gui_packet bad=packet(GUI_EVENT_MOVED);bad.message.data[0]=INT32_MAX;struct lg_event output;assert(lg_process(&app,&bad,&output)==-USER_EINVAL && app.x==10);
    bad=packet(GUI_EVENT_KEY);bad.sender=99;assert(lg_process(&app,&bad,&output)==-USER_EACCES);bad.sender=0;bad.message.object=99;assert(lg_process(&app,&bad,&output)==-USER_EACCES);bad.message.object=7;bad.message.epoch=10;assert(lg_process(&app,&bad,&output)==-USER_EACCES);
    mock.block_write=mock.block_commit=true;assert(lg_present(&app)==-USER_EAGAIN && app.upload==0 && app.publishing);assert(!lg_paint(&app));
    assert(lg_text(&app,2,"next frame"));publish();assert(app.dirty && app.generation==1 && mock.committed==2);uint32_t checksum=0;for (size_t i=0;i<SIZE;++i) checksum+=back[i];publish();uint32_t next=0;for (size_t i=0;i<SIZE;++i) next+=back[i];assert(checksum!=next && !app.dirty && !app.publishing && lg_present(&app)==0);
    assert(lg_init(&other,LG_API_VERSION,sizeof other,transport(),&mock,other_pixels,SIZE,W,H));assert(!other.window && !other.count && other.canvas.pixels!=app.canvas.pixels);
    for (unsigned int i=0;i<1000;++i) { struct gui_packet p=packet(GUI_EVENT_MOVE);p.message.data[0]=i%2 ? INT32_MIN:INT32_MAX;p.message.data[1]=(int32_t)(i*1234567u);p.message.data[4]=0;assert(!lg_process(&app,&p,&output)); }
    assert(lg_paint(&app) && guarded[0]==0xa5 && guarded[SIZE+1]==0xa5);
    assert(!lg_request_close(&app));e=process(packet(GUI_EVENT_CLOSED));assert(e.type==LG_CLOSE && app.closed);assert(!lg_shutdown(&app) && !lg_shutdown(&app) && mock.closed==1 && mock.destroyed==1);
    memset(&mock,0,sizeof mock);mock.fail_create=true;assert(lg_init(&app,LG_API_VERSION,sizeof app,transport(),&mock,guarded+1,SIZE,W,H));assert(lg_open(&app,"OOM")==-USER_ENOMEM && mock.closed==1 && !app.connected);
    memset(&mock,0,sizeof mock);mock.fail_send=1;assert(lg_init(&app,LG_API_VERSION,sizeof app,transport(),&mock,guarded+1,SIZE,W,H));assert(lg_open(&app,"backpressure")==-USER_EAGAIN && mock.closed==1);
    memset(&mock,0,sizeof mock);memset(stripe_guard,0xa5,sizeof stripe_guard);
    assert(!lg_init_stripes(&app,LG_API_VERSION,sizeof app,transport(),&mock,stripe_guard+1,W*4-1,W,H,&stripes,stripe_paint));
    assert(lg_init_stripes(&app,LG_API_VERSION,sizeof app,transport(),&mock,stripe_guard+1,sizeof stripe_guard-2,W,H,&stripes,stripe_paint));
    assert(app.canvas.height==7 && app.height==H && !lg_paint(&app));
    assert(lg_add(&app,1,LG_CHECKBOX,(struct gfx_rect){8,H-28,160,24},"Frozen"));assert(lg_value(&app,1,1,3));assert(!lg_open(&app,"Striped"));
    mock.block_write=mock.block_commit=true;assert(lg_present(&app)==-USER_EAGAIN && app.upload==0 && app.publishing);
    assert(lg_value(&app,1,2,3));publish();
    for(unsigned int y=0;y<H;++y)for(unsigned int x=0;x<W;++x){uint32_t p;memcpy(&p,back+(y*W+x)*4,4);assert(p==(0xff000000u|(y<<8)|1));}
    assert(app.dirty);publish();for(unsigned int y=0;y<H;++y){uint32_t p;memcpy(&p,back+y*W*4,4);assert(p==(0xff000000u|(y<<8)|2));}
    assert(stripe_guard[0]==0xa5 && stripe_guard[sizeof stripe_guard-1]==0xa5);assert(!lg_shutdown(&app));
    puts("OK: LibGUI lifecycle, controls, isolation, immutable full/striped uploads, EAGAIN/EBUSY retry, final short stripe, exact pixels and canaries.");
}
