#include <libgui.h>
#include <syscall_abi.h>
#include <runtime.h>
#include <utf8.h>
#include <grapheme.h>

static struct lg_widget *widget(struct lg_app *a,uint32_t id) {
    if (a && id) for (uint32_t i=0;i<a->count;++i) if (a->widgets[i].id==id) return &a->widgets[i];
    return NULL;
}
const struct lg_widget *lg_get(const struct lg_app *a,uint32_t id) { return widget((struct lg_app *)a,id); }
static bool text_valid(const char *s,size_t *bytes) {
    if (!s) return false;
    size_t n=0;while (n<LG_TEXT && s[n]) ++n;if (n==LG_TEXT) return false;
    for (size_t i=0;i<n;) { uint32_t cp;size_t z=utf8_decode(s+i,n-i,&cp);char out[4];size_t m=utf8_encode(cp,out);
        if (!z || z!=m || memcmp(s+i,out,z) || (cp<32 && cp!='\n' && cp!='\t') || cp==127) return false;
        i+=z;
    }
    *bytes=n;return true;
}
static bool interactive(const struct lg_widget *w) { return w && w->visible && w->enabled && (w->kind==LG_BUTTON || w->kind==LG_TEXTBOX || w->kind==LG_CHECKBOX || w->kind==LG_MENU || w->kind==LG_SLIDER || w->kind==LG_SCROLLBAR || w->kind==LG_DIALOG); }
struct lg_theme lg_theme_dark(void) { return (struct lg_theme){0xff15191f,0xff20262e,0xff303843,0xff414e5d,0xff243646,0xff25292f,0xffe8ebef,0xff8995a3,0xff80b8d9,0xff5e6b7b,0xffa2d6f5,6}; }
static bool init(struct lg_app *a,uint32_t version,uint32_t bytes,struct lg_transport io,void *ctx,void *pixels,size_t n,uint32_t w,uint32_t h,struct lg_stripes *stripes,lg_stripe_fn paint) {
    if (!a || version!=LG_API_VERSION || bytes!=sizeof *a || !pixels || !w || !h || w>1918 || h>1051 || w<158 || h<71 || (stripes ? (!paint || n<(size_t)w*4):n<(size_t)w*h*4) ||
        !io.open || !io.send || !io.receive || !io.close || !io.create || !io.write || !io.commit || !io.destroy) return false;
    uint32_t rows=stripes ? (uint32_t)(n/(w*4)):h;if(rows>h)rows=h;
    struct gfx_surface canvas={pixels,n,w,rows,w*4,GFX_ARGB8888};if (!gfx_surface_valid(&canvas)) return false;
    *a=(struct lg_app){.version=version,.bytes=bytes,.io=io,.io_context=ctx,.canvas=canvas,.theme=lg_theme_dark(),.dirty=true,.width=w,.height=h,.stripes=stripes};
    if(stripes)*stripes=(struct lg_stripes){.paint=paint,.start=SIZE_MAX};
    return true;
}
bool lg_init(struct lg_app *a,uint32_t version,uint32_t bytes,struct lg_transport io,void *ctx,void *pixels,size_t n,uint32_t w,uint32_t h) { return init(a,version,bytes,io,ctx,pixels,n,w,h,NULL,NULL); }
bool lg_init_stripes(struct lg_app *a,uint32_t version,uint32_t bytes,struct lg_transport io,void *ctx,void *pixels,size_t n,uint32_t w,uint32_t h,struct lg_stripes *stripes,lg_stripe_fn paint) { return stripes && init(a,version,bytes,io,ctx,pixels,n,w,h,stripes,paint); }
static struct gui_message message(struct lg_app *a,uint16_t op,uint64_t object) {
    return (struct gui_message){.minor=GUI_IPC_VERSION_MINOR,.opcode=op,.bytes=sizeof(struct gui_message),.request_id=++a->sequence,.epoch=a->connection.epoch,.object=object};
}
static int64_t send(struct lg_app *a,struct gui_message *m) { return a->io.send(a->io_context,a->connection.handle,m); }
int64_t lg_title(struct lg_app *a,const char *title) {
    size_t n;if (!a || !a->opened || a->closed || !text_valid(title,&n)) return -USER_EINVAL;
    for (size_t at=0;at<n;) { size_t z=n-at;if (z>16) z=16;struct gui_message m=message(a,GUI_REQUEST_TITLE_CHUNK,a->window);m.data[0]=(int32_t)at;m.data[1]=(int32_t)z;memcpy(m.data+2,title+at,z);int64_t r=send(a,&m);if (r) return r;at+=z; }
    struct gui_message m=message(a,GUI_REQUEST_TITLE_CHUNK,a->window);m.data[0]=(int32_t)n;return send(a,&m);
}
int64_t lg_open(struct lg_app *a,const char *title) {
    size_t n;if (!a || a->version!=LG_API_VERSION || a->connected || !text_valid(title,&n)) return -USER_EINVAL;
    int64_t r=a->io.open(a->io_context,&a->connection);if (r) return r;a->connected=true;a->closed=false;a->origin=false;a->focused=false;a->window=0;
    struct gui_message m=message(a,GUI_REQUEST_CREATE,0);m.data[0]=(int32_t)a->width+2;m.data[1]=(int32_t)a->height+29;
    r=send(a,&m);if (r) goto fail;
    for (unsigned int i=0;i<LG_EVENT_LIMIT && (!a->opened || !a->origin);++i) {
        struct gui_packet p;r=a->io.receive(a->io_context,a->connection.handle,&p,5000);if (r) goto fail;
        struct lg_event e;r=lg_process(a,&p,&e);if (r) goto fail;
    }
    if (!a->opened || !a->origin) { r=-USER_ETIMEDOUT;goto fail; }
    r=lg_title(a,title);if (r) goto fail;
    r=a->io.create(a->io_context,a->window,a->width,a->height);if (r<0) goto fail;
    a->surface=(uint64_t)r;a->dirty=true;return 0;
fail:
    (void)lg_shutdown(a);return r;
}
int64_t lg_request_close(struct lg_app *a) {
    if (!a || !a->opened || a->closed) return -USER_EINVAL;
    struct gui_message m=message(a,GUI_REQUEST_CLOSE,a->window);return send(a,&m);
}
int64_t lg_shutdown(struct lg_app *a) {
    if (!a) return -USER_EINVAL;
    int64_t result=0;
    if (a->surface) { result=a->io.destroy(a->io_context,a->surface);if (result==-USER_EACCES || result==-USER_ENOTCONN) result=0;a->surface=0; }
    if (a->connected) { int64_t r=a->io.close(a->io_context,a->connection.handle);if (!result && r!=-USER_ENOTCONN) result=r; }
    a->connected=a->opened=a->publishing=false;a->closed=true;a->capture=a->menu=a->modal=0;return result;
}
void lg_invalidate(struct lg_app *a) { if (a) a->dirty=true; }
void lg_on_draw(struct lg_app *a,lg_draw_fn draw,void *ctx) { if (a) { a->draw=draw;a->draw_context=ctx;lg_invalidate(a); } }
bool lg_set_theme(struct lg_app *a,const struct lg_theme *t) {
    if (!a || !t || t->radius>16) return false;
    const uint32_t colors[]={t->background,t->panel,t->normal,t->hover,t->pressed,t->disabled,t->text,t->muted,t->accent,t->border,t->focus};
    for (unsigned int i=0;i<sizeof colors/sizeof *colors;++i) if ((colors[i]>>24)!=255) return false;
    a->theme=*t;lg_invalidate(a);return true;
}
bool lg_add(struct lg_app *a,uint32_t id,enum lg_kind kind,struct gfx_rect r,const char *s) {
    size_t n;if (!a || !id || widget(a,id) || a->count==LG_WIDGETS || kind<LG_LABEL || kind>LG_DIALOG || !r.width || !r.height || r.x<0 || r.y<0 ||
        (uint64_t)r.x+r.width>a->width || (uint64_t)r.y+r.height>a->height || !text_valid(s,&n)) return false;
    if (kind==LG_TEXTBOX) for (size_t i=0;i<n;++i) if (s[i]=='\n' || s[i]=='\t') return false;
    struct lg_widget *w=&a->widgets[a->count++];*w=(struct lg_widget){.id=id,.kind=kind,.rect=r,.maximum=100,.enabled=true,.visible=kind!=LG_DIALOG};memcpy(w->text,s,n+1);w->cursor=n;lg_invalidate(a);return true;
}
bool lg_text(struct lg_app *a,uint32_t id,const char *s) {
    struct lg_widget *w=widget(a,id);size_t n;if (!w || !text_valid(s,&n)) return false;
    if (w->kind==LG_TEXTBOX) for (size_t i=0;i<n;++i) if (s[i]=='\n' || s[i]=='\t') return false;
    memcpy(w->text,s,n+1);w->cursor=n;lg_invalidate(a);return true;
}
bool lg_value(struct lg_app *a,uint32_t id,int32_t value,int32_t maximum) {
    struct lg_widget *w=widget(a,id);if (!w || maximum<=0 || maximum>1000000 || value<0 || value>maximum) return false;
    w->value=value;w->maximum=maximum;lg_invalidate(a);return true;
}
bool lg_focus(struct lg_app *a,uint32_t id) {
    struct lg_widget *w=widget(a,id);if (id && (!interactive(w) || (a->modal && id!=a->modal))) return false;
    if (!a) return false;
    a->focus=id;lg_invalidate(a);return true;
}
static void reset(struct lg_app *a) { a->capture=a->hover=a->menu=0;a->buttons=0;lg_invalidate(a); }
bool lg_enable(struct lg_app *a,uint32_t id,bool enabled) { struct lg_widget *w=widget(a,id);if (!w) return false;if (!enabled && a->modal==id) (void)lg_dialog(a,id,false);w->enabled=enabled;if (!enabled) { if (a->focus==id) a->focus=0;reset(a); }lg_invalidate(a);return true; }
bool lg_show(struct lg_app *a,uint32_t id,bool shown) { struct lg_widget *w=widget(a,id);if (!w || w->kind==LG_DIALOG) return false;w->visible=shown;if (!shown) { if (a->focus==id) a->focus=0;reset(a); }lg_invalidate(a);return true; }
enum lg_state lg_state(const struct lg_app *a,uint32_t id) { const struct lg_widget *w=lg_get(a,id);return !w || !w->enabled ? LG_DISABLED:a->capture==id ? LG_PRESSED:a->hover==id ? LG_HOVER:LG_NORMAL; }
bool lg_dialog(struct lg_app *a,uint32_t id,bool show) {
    struct lg_widget *w=widget(a,id);if (!w || w->kind!=LG_DIALOG || !w->enabled || (show && a->modal && a->modal!=id)) return false;
    reset(a);w->visible=show;
    if (show) { if (!a->modal) a->saved_focus=a->focus;a->modal=id;a->focus=id; }
    else if (a->modal==id) { a->modal=0;a->focus=0;if (interactive(widget(a,a->saved_focus))) a->focus=a->saved_focus; }
    lg_invalidate(a);return true;
}
static bool inside(struct gfx_rect r,int32_t x,int32_t y) { return x>=r.x && y>=r.y && (int64_t)x<r.x+(int64_t)r.width && (int64_t)y<r.y+(int64_t)r.height; }
static unsigned int options(const struct lg_widget *w) { unsigned int n=1;for (size_t i=0;w->text[i];++i) if (w->text[i]=='\n') ++n;return n>8 ? 8:n; }
static struct gfx_rect menu_rect(const struct lg_app *a,const struct lg_widget *w) {
    uint32_t height=options(w)*20;int32_t y=w->rect.y+(int32_t)w->rect.height;if ((uint64_t)y+height>a->height) y=w->rect.y-(int32_t)height;if (y<0) y=0;
    return (struct gfx_rect){w->rect.x,y,w->rect.width,height};
}
static uint32_t hit(struct lg_app *a,int32_t x,int32_t y) {
    if (a->modal) return inside(widget(a,a->modal)->rect,x,y) ? a->modal:0;
    const struct lg_widget *menu=widget(a,a->menu);if (menu && inside(menu_rect(a,menu),x,y)) return menu->id;
    for (uint32_t i=a->count;i>0;--i) if (interactive(&a->widgets[i-1]) && inside(a->widgets[i-1].rect,x,y)) return a->widgets[i-1].id;
    return 0;
}
static void event(struct lg_event *e,enum lg_event_type type,const struct lg_widget *w) { *e=(struct lg_event){type,w ? w->id:0,w ? w->value:0}; }
static void adjust(struct lg_app *a,struct lg_widget *w,int32_t value,struct lg_event *e) {
    if (value<0) value=0;
    if (value>w->maximum) value=w->maximum;
    if (w->value!=value) { w->value=value;event(e,LG_CHANGE,w);lg_invalidate(a); }
}
static void drag(struct lg_app *a,struct lg_widget *w,int32_t x,int32_t y,struct lg_event *e) {
    int32_t offset=w->kind==LG_SCROLLBAR ? y-w->rect.y:x-w->rect.x;uint32_t size=w->kind==LG_SCROLLBAR ? w->rect.height:w->rect.width;
    if (offset<0) offset=0;
    if ((uint32_t)offset>=size) offset=(int32_t)size-1;
    adjust(a,w,size>1 ? (int32_t)((int64_t)offset*w->maximum/(size-1)):0,e);
}
static void activate(struct lg_app *a,struct lg_widget *w,struct lg_event *e) {
    if (w->kind==LG_CHECKBOX) { w->value=!w->value;event(e,LG_CHANGE,w); }
    else if (w->kind==LG_MENU) a->menu=a->menu==w->id ? 0:w->id;
    else if (w->kind==LG_DIALOG) { event(e,LG_ACTIVATE,w);(void)lg_dialog(a,w->id,false); }
    else if (w->kind==LG_BUTTON) event(e,LG_ACTIVATE,w);
    lg_invalidate(a);
}
static void tab(struct lg_app *a,bool back) {
    if (a->modal) { a->focus=a->modal;return; }
    uint32_t at=back && !a->focus ? 1:0;for (uint32_t i=0;i<a->count;++i) if (a->widgets[i].id==a->focus) at=i+1;
    for (uint32_t n=0;n<a->count;++n) { uint32_t i=back ? (at+a->count-2-n+a->count)%a->count:(at+n)%a->count;if (interactive(&a->widgets[i]) && a->widgets[i].kind!=LG_DIALOG) { a->focus=a->widgets[i].id;break; } }
    lg_invalidate(a);
}
static void insert(struct lg_app *a,struct lg_widget *w,uint32_t cp,struct lg_event *e) {
    if (cp<32 || cp==127) return;
    char encoded[4];size_t z=utf8_encode(cp,encoded),n=strlen(w->text);if (!z || n+z>=LG_TEXT) return;
    memmove(w->text+w->cursor+z,w->text+w->cursor,n-w->cursor+1);memcpy(w->text+w->cursor,encoded,z);w->cursor+=z;event(e,LG_CHANGE,w);lg_invalidate(a);
}
static void key(struct lg_app *a,const struct gui_message *m,struct lg_event *e) {
    if (!m->data[5]) return;
    uint32_t code=(uint32_t)m->data[1],mods=(uint32_t)m->data[2],cp=(uint32_t)m->data[3];if (!code) code=(uint32_t)m->data[0];
    if (code==0xf || cp=='\t') { tab(a,(mods&1)!=0);return; }
    struct lg_widget *w=widget(a,a->focus);if (!interactive(w)) return;
    if (code==1) { if (a->menu) { a->menu=0;lg_invalidate(a); }else if (a->modal) { event(e,LG_ACTIVATE,w);(void)lg_dialog(a,a->modal,false); }return; }
    if (w->kind==LG_TEXTBOX) {
        size_t n=strlen(w->text),from=w->cursor,to=from;
        if (code==0x14b) w->cursor=grapheme_prev(w->text,w->cursor);
        else if (code==0x14d) w->cursor=grapheme_next(w->text,n,w->cursor);
        else if (code==0x147) w->cursor=0;
        else if (code==0x14f) w->cursor=n;
        else if (code==0xe && from) { from=grapheme_prev(w->text,from);memmove(w->text+from,w->text+to,n-to+1);w->cursor=from;event(e,LG_CHANGE,w); }
        else if (code==0x153 && from<n) { to=grapheme_next(w->text,n,from);memmove(w->text+from,w->text+to,n-to+1);event(e,LG_CHANGE,w); }
        else if (!(mods&6)) { insert(a,w,cp,e);insert(a,w,(uint32_t)m->data[4],e); }
        lg_invalidate(a);return;
    }
    if (w->kind==LG_SLIDER || w->kind==LG_SCROLLBAR) {
        if (code==0x14b || code==0x150) adjust(a,w,w->value-1,e);
        if (code==0x14d || code==0x148) adjust(a,w,w->value+1,e);
        if (code==0x147) adjust(a,w,0,e);
        if (code==0x14f) adjust(a,w,w->maximum,e);
        return;
    }
    if (w->kind==LG_MENU && (code==0x148 || code==0x150)) { int32_t n=(int32_t)options(w);w->value=(w->value+(code==0x150 ? 1:n-1))%n;a->menu=w->id;event(e,LG_CHANGE,w);lg_invalidate(a);return; }
    if (cp==' ' || cp=='\n' || code==0x1c) { if (w->kind==LG_MENU && a->menu==w->id) { a->menu=0;event(e,LG_CHANGE,w);lg_invalidate(a); }else activate(a,w,e); }
}
int64_t lg_process(struct lg_app *a,const struct gui_packet *p,struct lg_event *e) {
    if (!a || !p || !e || !a->connected) return -USER_EINVAL;
    *e=(struct lg_event){0};const struct gui_message *m=&p->message;
    if (m->major || m->minor!=GUI_IPC_VERSION_MINOR || m->bytes!=sizeof *m || m->reserved || m->request_id || m->flags!=GUI_MESSAGE_EVENT || m->epoch!=a->connection.epoch) return -USER_EACCES;
    bool input=m->opcode>=GUI_EVENT_KEY && m->opcode<=GUI_EVENT_SCROLL;
    if ((input || m->opcode==GUI_EVENT_LOST) ? p->sender!=0:m->opcode==GUI_EVENT_CREATED ? p->sender==0:p->sender!=a->server) return -USER_EACCES;
    if (m->opcode==GUI_EVENT_CREATED) { if (a->opened || !m->object || m->data[0]<160 || m->data[1]<100 || m->data[0]>1920 || m->data[1]>1080) return -USER_EINVAL;a->server=p->sender;a->window=m->object;a->opened=true;a->outer_width=(uint32_t)m->data[0];a->outer_height=(uint32_t)m->data[1];return 0; }
    if (m->opcode==GUI_EVENT_LOST) { reset(a);event(e,LG_LOST,NULL);if (m->data[1]) { a->closed=true;return -USER_ENOTCONN; }return 0; }
    if (!a->opened || m->object!=a->window) return -USER_EACCES;
    switch (m->opcode) {
    case GUI_EVENT_CLOSED:a->closed=true;reset(a);event(e,LG_CLOSE,NULL);return 0;
    case GUI_EVENT_FOCUS:a->focused=m->data[0]!=0;if (!a->focused) reset(a);event(e,LG_FOCUS,NULL);return 0;
    case GUI_EVENT_MOVED:if (m->data[0]< -8192 || m->data[0]>8192 || m->data[1]< -8192 || m->data[1]>8192) return -USER_EINVAL;a->x=m->data[0];a->y=m->data[1];a->origin=true;return 0;
    case GUI_EVENT_RESIZED:if (m->data[0]<160 || m->data[1]<100 || m->data[0]>1920 || m->data[1]>1080) return -USER_EINVAL;a->outer_width=(uint32_t)m->data[0];a->outer_height=(uint32_t)m->data[1];lg_invalidate(a);event(e,LG_REDRAW,NULL);return 0;
    case GUI_EVENT_MINIMIZED:a->hidden=true;reset(a);return 0;
    case GUI_EVENT_RESTORED:case GUI_EVENT_MAXIMIZED:a->hidden=false;lg_invalidate(a);return 0;
    case GUI_EVENT_KEY:if (a->focused) key(a,m,e);return 0;
    case GUI_EVENT_SCROLL:{ struct lg_widget *w=widget(a,a->focus);if (a->focused && interactive(w) && (w->kind==LG_SCROLLBAR || w->kind==LG_SLIDER)) { int64_t v=(int64_t)w->value-m->data[2];adjust(a,w,v<0 ? 0:v>w->maximum ? w->maximum:(int32_t)v,e); }return 0; }
    case GUI_EVENT_MOVE:case GUI_EVENT_BUTTON:break;
    default:return -USER_EINVAL;
    }
    if (!a->origin || !a->focused) return 0;
    if (m->data[5]&7) { reset(a);event(e,LG_LOST,NULL);return 0; }
    int64_t px=(int64_t)m->data[0]-a->x-1,py=(int64_t)m->data[1]-a->y-28;
    int32_t x=px<0 ? -1:px>=(int64_t)a->outer_width-2 ? (int32_t)a->width:(int32_t)(px*(int64_t)a->width/(a->outer_width-2));
    int32_t y=py<0 ? -1:py>=(int64_t)a->outer_height-29 ? (int32_t)a->height:(int32_t)(py*(int64_t)a->height/(a->outer_height-29));
    uint32_t under=hit(a,x,y);if (a->hover!=under) { a->hover=under;lg_invalidate(a); }
    uint8_t buttons=(uint8_t)m->data[m->opcode==GUI_EVENT_MOVE ? 4:2];bool down=(buttons&1)!=0,old=(a->buttons&1)!=0;a->buttons=buttons;
    struct lg_widget *w=widget(a,a->capture);
    if (w && down && (w->kind==LG_SLIDER || w->kind==LG_SCROLLBAR)) drag(a,w,x,y,e);
    if (down && !old) {
        w=widget(a,under);if (w) { a->capture=a->focus=under;if (w->kind==LG_TEXTBOX) w->cursor=strlen(w->text);
            if (w->kind==LG_SLIDER || w->kind==LG_SCROLLBAR) drag(a,w,x,y,e); }
        if (a->menu && under!=a->menu) a->menu=0;
        lg_invalidate(a);
    }
    if (!down && old) {
        w=widget(a,a->capture);a->capture=0;if (w && under==w->id) {
            if (w->kind==LG_MENU && a->menu==w->id && inside(menu_rect(a,w),x,y)) { struct gfx_rect r=menu_rect(a,w);w->value=(y-r.y)/20;a->menu=0;event(e,LG_CHANGE,w); }
            else activate(a,w,e);
        }lg_invalidate(a);
    }
    return 0;
}
int64_t lg_next(struct lg_app *a,uint64_t timeout,struct lg_event *e) { if (!a || !e || !a->connected) return -USER_EINVAL;*e=(struct lg_event){0};struct gui_packet p;int64_t r=a->io.receive(a->io_context,a->connection.handle,&p,timeout);return r ? r:lg_process(a,&p,e); }
static void label(struct gfx_context *c,struct gfx_rect r,const char *s,uint32_t ink,bool center) {
    struct gfx_text_options t=gfx_text_defaults();t.style.foreground=ink;t.vertical=GFX_TEXT_MIDDLE;t.horizontal=center ? GFX_TEXT_CENTER:GFX_TEXT_LEFT;
    (void)gfx_text_draw(c,r,font_builtin(),&t,s,strlen(s),NULL);
}
static void choice(const struct lg_widget *w,unsigned int at,char out[LG_TEXT]) {
    size_t n=0;unsigned int line=0;for (size_t i=0;w->text[i];++i) { if (w->text[i]=='\n') { if (line==at) break;++line;continue; }if (line==at && n<LG_TEXT-1) out[n++]=w->text[i]; }out[n]=0;
}
static void paint_widget(struct lg_app *a,struct gfx_context *c,const struct lg_widget *w) {
    struct lg_theme t=a->theme;struct gfx_rect r=w->rect;enum lg_state state=lg_state(a,w->id);uint32_t ink=w->enabled ? t.text:t.muted;
    struct gfx_context clipped=*c;if (!gfx_set_clip(&clipped,r)) return;c=&clipped;
    uint32_t bg=state==LG_DISABLED ? t.disabled:state==LG_PRESSED ? t.pressed:state==LG_HOVER ? t.hover:t.normal;
    if (w->kind==LG_LABEL) { label(c,r,w->text,ink,false);return; }
    if (w->kind==LG_PANEL) { (void)gfx_round_rect(c,r,t.radius,t.panel,true,true);label(c,(struct gfx_rect){r.x+6,r.y+2,r.width>12 ? r.width-12:1,20},w->text,t.muted,false);return; }
    if (w->kind==LG_CHECKBOX) {
        struct gfx_rect box={r.x,r.y+(int32_t)r.height/2-7,14,14};(void)gfx_round_rect(c,box,3,w->value ? t.accent:bg,true,true);
        if (w->value) { (void)gfx_line(c,box.x+3,box.y+7,box.x+6,box.y+10,t.background);(void)gfx_line(c,box.x+6,box.y+10,box.x+11,box.y+4,t.background); }
        label(c,(struct gfx_rect){r.x+20,r.y,r.width>20 ? r.width-20:1,r.height},w->text,ink,false);
    } else if (w->kind==LG_SLIDER || w->kind==LG_SCROLLBAR || w->kind==LG_PROGRESS) {
        (void)gfx_round_rect(c,r,t.radius,t.panel,true,true);
        uint32_t span=w->kind==LG_SCROLLBAR ? r.height:r.width,position=(uint32_t)((uint64_t)w->value*span/(uint32_t)w->maximum);
        struct gfx_rect fill=r;if (w->kind==LG_SCROLLBAR) { uint32_t thumb=span<18 ? span:18;fill.y+=(int32_t)((uint64_t)w->value*(span-thumb)/(uint32_t)w->maximum);fill.height=thumb; }
        else if (w->kind==LG_SLIDER) { uint32_t thumb=span<12 ? span:12;fill.x+=(int32_t)((uint64_t)w->value*(span-thumb)/(uint32_t)w->maximum);fill.width=thumb; }
        else fill.width=position;
        if (fill.width && fill.height) (void)gfx_round_rect(c,fill,t.radius,w->enabled ? t.accent:t.muted,true,true);
    } else {
        (void)gfx_round_rect(c,r,t.radius,w->kind==LG_TEXTBOX ? t.background:bg,true,true);(void)gfx_round_rect(c,r,t.radius,t.border,false,true);
        struct gfx_rect text={r.x+6,r.y,r.width>12 ? r.width-12:1,r.height};
        if (w->kind==LG_MENU) { char out[LG_TEXT];choice(w,(unsigned int)w->value,out);label(c,text,out,ink,false); }
        else if (w->kind==LG_TEXTBOX) {
            size_t start=0,columns=(r.width>16 ? r.width-16:1)/8;if (!columns) columns=1;
            while (start<w->cursor && grapheme_columns(w->text+start,w->cursor-start)>=columns) start=grapheme_next(w->text,strlen(w->text),start);
            label(c,text,w->text+start,ink,false);
            if (a->focused && a->focus==w->id) { int32_t x=r.x+6+(int32_t)grapheme_columns(w->text+start,w->cursor-start)*8;(void)gfx_line(c,x,r.y+4,x,r.y+(int32_t)r.height-5,t.accent); }
        } else label(c,text,w->text,ink,true);
    }
    if (a->focused && a->focus==w->id) (void)gfx_round_rect(c,r,t.radius,t.focus,false,true);
}
bool lg_paint(struct lg_app *a) {
    if (!a || a->publishing || a->stripes) return false;
    struct gfx_context c;if (!gfx_context_init(&c,&a->canvas) || !gfx_clear(&c,a->theme.background)) return false;
    for (uint32_t i=0;i<a->count;++i) if (a->widgets[i].visible && a->widgets[i].kind!=LG_DIALOG) paint_widget(a,&c,&a->widgets[i]);
    if (a->draw && !a->draw(a->draw_context,&c)) return false;
    const struct lg_widget *w=widget(a,a->menu);
    if (w && w->visible) { struct gfx_rect r=menu_rect(a,w);(void)gfx_round_rect(&c,r,a->theme.radius,a->theme.panel,true,true);for (unsigned int i=0;i<options(w);++i) { struct gfx_rect row={r.x,r.y+(int32_t)i*20,r.width,20};if ((unsigned int)w->value==i) (void)gfx_fill_rect(&c,row,a->theme.pressed);char out[LG_TEXT];choice(w,i,out);row.x+=4;row.width=row.width>8 ? row.width-8:1;label(&c,row,out,a->theme.text,false); } }
    w=widget(a,a->modal);if (w && w->visible) { (void)gfx_fill_rect(&c,(struct gfx_rect){0,0,(uint32_t)a->canvas.width,(uint32_t)a->canvas.height},0xa0000000);(void)gfx_round_rect(&c,w->rect,a->theme.radius,a->theme.panel,true,true);struct gfx_text_options t=gfx_text_defaults();t.style.foreground=a->theme.text;t.wrap=GFX_TEXT_WRAP_WORD;(void)gfx_text_draw(&c,(struct gfx_rect){w->rect.x+8,w->rect.y+8,w->rect.width>16 ? w->rect.width-16:1,w->rect.height>36 ? w->rect.height-36:1},font_builtin(),&t,w->text,strlen(w->text),NULL);label(&c,(struct gfx_rect){w->rect.x,w->rect.y+(int32_t)w->rect.height-24,w->rect.width,20},"OK [Enter / Esc]",a->theme.accent,true); }
    return true;
}
int64_t lg_present(struct lg_app *a) {
    if (!a || !a->opened || a->closed || !a->surface) return -USER_ENOTCONN;
    if (a->hidden && !a->publishing) return 0;
    if (!a->publishing) { if (!a->dirty) return 0;if(a->stripes){a->stripes->frozen=*a;a->stripes->start=SIZE_MAX;}else if (!lg_paint(a)) return -USER_EINVAL;a->dirty=false;a->publishing=true;a->upload=0; }
    size_t bytes=(size_t)a->width*a->height*4;
    for (unsigned int batch=0;batch<8 && a->upload<bytes;++batch) {
        size_t n=bytes-a->upload,local=a->upload;
        if(a->stripes){struct lg_stripes *s=a->stripes;size_t capacity=a->canvas.pitch*a->canvas.height,start=a->upload/capacity*capacity;
            if(s->start!=start){size_t amount=bytes-start;if(amount>capacity)amount=capacity;struct gfx_surface surface=a->canvas;surface.height=amount/surface.pitch;struct gfx_context c;
                if(!gfx_context_init(&c,&surface) || !s->paint(&s->frozen,&c,(uint32_t)(start/surface.pitch)))return -USER_EINVAL;
                s->start=start;s->bytes=amount;}
            local=a->upload-start;if(n>s->bytes-local)n=s->bytes-local;
        }
        if(n>4096)n=4096;
        int64_t r=a->io.write(a->io_context,a->surface,a->upload,a->canvas.pixels+local,(uint32_t)n);if(r)return r;a->upload+=n;
    }
    if (a->upload<bytes) return -USER_EAGAIN;
    int64_t r=a->io.commit(a->io_context,a->surface);if (r>0) { a->generation=(uint64_t)r;a->publishing=false; }return r;
}
