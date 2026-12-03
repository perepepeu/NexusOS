#include <desktop.h>
#include <graphics_text.h>
#include <runtime.h>
const char *desk_app_name(uint32_t app,uint32_t locale) {
    static const char *const names[2][DESK_APPS]={{"Informações","Aparência","Controles","Notas"},{"System info","Appearance","Controls","Notes"}};
    return app<DESK_APPS && locale<2 ? names[locale][app]:"?";
}
static bool inside(struct gfx_rect r,int32_t x,int32_t y) { return x>=r.x && y>=r.y && (int64_t)x<(int64_t)r.x+r.width && (int64_t)y<(int64_t)r.y+r.height; }
static void text(struct gfx_context *c,struct gfx_rect r,const char *s,uint32_t ink) {
    ui_text(c,r,s,ink,UI_BODY,false);
}
static bool icon_raster(unsigned int index,struct gfx_surface *s) {
    struct gfx_context c;if(!gfx_context_init(&c,s))return false;(void)gfx_clear(&c,0);
    (void)gfx_round_rect(&c,(struct gfx_rect){1,1,38,38},10,0xff343a43,true,true);
    (void)gfx_round_rect(&c,(struct gfx_rect){1,1,38,38},10,0xff6b737e,false,true);
    if(index==0){(void)gfx_circle(&c,20,20,11,UI_TEXT,false,true);(void)gfx_circle(&c,20,14,1,UI_TEXT,true,true);(void)gfx_fill_rect(&c,(struct gfx_rect){19,18,2,9},UI_TEXT);}
    else if(index==1){for(int i=0;i<3;++i){int y=12+i*8;(void)gfx_fill_rect(&c,(struct gfx_rect){10,y,20,1},UI_TEXT);(void)gfx_round_rect(&c,(struct gfx_rect){i==1 ? 23:14,y-3,4,7},2,UI_TEXT,true,true);}}
    else if(index==2){(void)gfx_round_rect(&c,(struct gfx_rect){8,10,24,20},4,UI_TEXT,false,true);(void)gfx_line(&c,13,16,17,20,UI_TEXT);(void)gfx_line(&c,17,20,13,24,UI_TEXT);(void)gfx_fill_rect(&c,(struct gfx_rect){21,24,6,1},UI_TEXT);}
    else{(void)gfx_round_rect(&c,(struct gfx_rect){12,8,17,24},3,UI_TEXT,false,true);for(int i=0;i<3;++i)(void)gfx_fill_rect(&c,(struct gfx_rect){16,16+i*5,9,1},UI_TEXT);}
    return true;
}
bool desk_init(struct desktop *d,uint32_t w,uint32_t h,const struct desktop_preferences *p,uint32_t locale) {
    if(!d || w<640 || h<480 || w>1920 || h>1080 || !desktop_preferences_valid(p) || locale>1)return false;
    *d=(struct desktop){.width=w,.height=h,.locale=locale,.preferences=*p,.x=-1,.y=-1};
    for(unsigned int i=0;i<DESK_APPS;++i) {
        d->icon_size[i]=40;d->magnify[i].to=(struct anim_pose){{0,0,40,40},255};
        struct gfx_surface s={d->originals[i],sizeof d->originals[i],40,40,160,GFX_ARGB8888};
        if(!icon_raster(i,&s))return false;
    }
    return true;
}
bool desk_preferences(struct desktop *d,const struct desktop_preferences *p,uint32_t locale) {
    if(!d || !desktop_preferences_valid(p) || locale>1)return false;
    d->preferences=*p;d->locale=locale;
    if(!p->magnify) for(unsigned int i=0;i<DESK_APPS;++i) { anim_finish(&d->magnify[i]);d->magnify[i].to=(struct anim_pose){{0,0,40,40},255};d->icon_size[i]=40; }
    return true;
}
void desk_program(struct desktop *d,uint32_t app,uint64_t pid) { if(d && app<DESK_APPS)d->pids[app]=pid; }
int desk_program_for_pid(const struct desktop *d,uint64_t pid) { if(d && pid)for(unsigned int i=0;i<DESK_APPS;++i)if(d->pids[i]==pid)return (int)i;return -1; }
bool desk_can_apply(const struct desktop *d,uint64_t pid) { return d && pid && d->pids[1]==pid; }
void desk_refresh(struct desktop *d,const struct window_manager *m) {
    if(!d || !m)return;
    d->count=0;d->focus=m->focus;d->focus_pid=0;
    for(unsigned int i=0;i<WM_MAX;++i) if(m->windows[i].id) {
        const struct wm_window *w=&m->windows[i];struct desk_window *out=&d->windows[d->count++];
        *out=(struct desk_window){.id=w->id,.pid=w->pid,.minimized=w->state==WM_MINIMIZED};memcpy(out->title,w->title,sizeof out->title);
        if(w->id==m->focus)d->focus_pid=w->pid;
    }
    if(d->selection>=d->count && d->menu==DESK_WINDOWS)d->selection=0;
}
struct gfx_rect desk_dock(const struct desktop *d) { return d ? (struct gfx_rect){((int32_t)d->width-288)/2,(int32_t)d->height-86,288,72}:(struct gfx_rect){0}; }
int desk_hover(const struct desktop *d) { if(!d)return -1;struct gfx_rect dock=desk_dock(d);if(!inside(dock,d->x,d->y) || d->x<dock.x+8)return -1;int index=(d->x-dock.x-8)/68;return index<4 ? index:-1; }
struct gfx_rect desk_icon(const struct desktop *d,uint32_t app) {
    if(!d || app>=DESK_APPS)return (struct gfx_rect){0};
    struct gfx_rect dock=desk_dock(d);uint32_t size=d->icon_size[app];
    return (struct gfx_rect){dock.x+42+(int32_t)app*68-(int32_t)size/2,(int32_t)d->height-32-(int32_t)size,size,size};
}
bool desk_tick(struct desktop *d,uint64_t now) {
    if(!d)return false;
    if(now<d->last_time)now=d->last_time;
    d->last_time=now;bool changed=false;
    for(unsigned int i=0;i<DESK_APPS;++i)if(d->magnify[i].active) { uint32_t old=d->icon_size[i];d->icon_size[i]=anim_sample(&d->magnify[i],now).rect.width;changed|=old!=d->icon_size[i]; }
    return changed;
}
bool desk_animating(const struct desktop *d) { if(d)for(unsigned int i=0;i<DESK_APPS;++i)if(d->magnify[i].active)return true;return false; }
static void magnify(struct desktop *d,uint64_t now) {
    (void)desk_tick(d,now);struct gfx_rect dock=desk_dock(d);
    for(unsigned int i=0;i<DESK_APPS;++i) {
        int64_t distance=(int64_t)d->x-(dock.x+42+(int32_t)i*68);if(distance<0)distance=-distance;
        uint32_t target=d->preferences.magnify && d->y>=dock.y-12 && d->y<(int32_t)d->height-8 && distance<64 ? 40+(uint32_t)((64-distance)*12/64):40;
        if(d->magnify[i].to.rect.width!=target) (void)anim_start(&d->magnify[i],ANIM_GEOMETRY,(struct anim_pose){{0,0,d->icon_size[i],d->icon_size[i]},255},(struct anim_pose){{0,0,target,target},255},d->last_time,120,ANIM_SMOOTH);
    }
}
static struct gfx_rect menu_rect(const struct desktop *d) {
    if(d->menu==DESK_NEXUS)return (struct gfx_rect){8,28,192,176};
    if(d->menu==DESK_WINDOWS)return (struct gfx_rect){100,28,272,(d->count ? d->count:1)*24+8};
    if(d->menu==DESK_POWER)return (struct gfx_rect){(int32_t)d->width-192,28,184,80};
    return (struct gfx_rect){((int32_t)d->width-296)/2,((int32_t)d->height-128)/2,296,128};
}
struct gfx_rect desk_popup(const struct desktop *d) { return d && d->menu!=DESK_MENU_NONE ? menu_rect(d):(struct gfx_rect){0}; }
static void choose(struct desktop *d,uint32_t index,struct desk_action *a) {
    if(d->menu==DESK_NEXUS) {
        if(index<4)*a=(struct desk_action){DESK_LAUNCH,index,0};
        else if(index==4) { d->menu=DESK_WINDOWS;d->selection=0;return; }
        else if(index==5) { d->menu=DESK_POWER;d->selection=0;return; }
        else if(index==6)a->kind=DESK_EXIT;
    }else if(d->menu==DESK_WINDOWS && index<d->count)*a=(struct desk_action){.kind=DESK_SELECT,.window=d->windows[index].id};
    else if(d->menu==DESK_POWER && index<2) { d->confirmation=index ? DESK_REBOOT:DESK_SHUTDOWN;d->menu=DESK_CONFIRM;d->selection=0;return; }
    else if(d->menu==DESK_CONFIRM && index==0)a->kind=d->confirmation;
    d->menu=DESK_MENU_NONE;
}
void desk_cancel_input(struct desktop *d) { if(d) { d->left=d->captured=false;d->menu=DESK_MENU_NONE; } }
bool desk_pointer(struct desktop *d,int32_t x,int32_t y,uint8_t buttons,bool background,uint64_t now,struct desk_action *a) {
    if(!d || !a || (buttons&~7u))return false;
    *a=(struct desk_action){0};d->x=x;d->y=y;magnify(d,now);
    bool pressed=(buttons&1)!=0,rising=pressed && !d->left,owned=d->captured;d->left=pressed;
    if(d->menu!=DESK_MENU_NONE && inside(menu_rect(d),x,y)) {
        struct gfx_rect r=menu_rect(d);
        if(d->menu==DESK_CONFIRM) { if(y>=r.y+88)d->selection=x<r.x+(int32_t)r.width/2 ? 0:1; }
        else if(y>=r.y+4)d->selection=(uint32_t)(y-r.y-4)/24;
    }
    if(!pressed)d->captured=false;
    if(!rising)return owned || (d->menu!=DESK_MENU_NONE && inside(menu_rect(d),x,y));
    if(d->menu!=DESK_MENU_NONE) {
        struct gfx_rect r=menu_rect(d);d->captured=true;
        if(inside(r,x,y)) {
            if(d->menu==DESK_CONFIRM) { if(inside((struct gfx_rect){r.x+12,r.y+88,132,28},x,y))choose(d,0,a);else if(inside((struct gfx_rect){r.x+152,r.y+88,132,28},x,y))choose(d,1,a); }
            else if(y>=r.y+4)choose(d,(uint32_t)(y-r.y-4)/24,a);
        }else d->menu=DESK_MENU_NONE;
        return true;
    }
    if(y>=0 && y<DESK_TOP) {
        if(x>=8 && x<92)d->menu=DESK_NEXUS;
        else if(x>=100 && x<240)d->menu=DESK_WINDOWS;
        else if(x>=(int32_t)d->width-34)d->menu=DESK_POWER;
        else if(x>=(int32_t)d->width-200 && x<(int32_t)d->width-104)*a=(struct desk_action){DESK_LAUNCH,1,0};
        d->selection=0;d->captured=true;return true;
    }
    struct gfx_rect dock=desk_dock(d);
    if(inside(dock,x,y)) { int32_t index=(x-dock.x-8)/68;if(x>=dock.x+8 && index>=0 && index<4)*a=(struct desk_action){DESK_LAUNCH,(uint32_t)index,0};d->captured=true;return true; }
    (void)background;
    return false;
}
bool desk_key(struct desktop *d,uint32_t code,uint32_t modifiers,bool pressed,struct desk_action *a) {
    if(!d || !a)return false;
    *a=(struct desk_action){0};
    if(code==0x58) { if(pressed)a->kind=DESK_EXIT;return true; }
    if(code==0xf && (modifiers&4)) {
        if(pressed && d->count) { uint32_t at=0;for(unsigned int i=0;i<d->count;++i)if(d->windows[i].id==d->focus)at=i;
            at=(at+d->count+((modifiers&1) ? d->count-1:1))%d->count;*a=(struct desk_action){.kind=DESK_SELECT,.window=d->windows[at].id}; }
        return true;
    }
    if(code==1 && (modifiers&2)) { if(pressed){d->menu=DESK_NEXUS;d->selection=0;}return true; }
    if(d->menu==DESK_MENU_NONE)return false;
    if(pressed) {
        uint32_t count=d->menu==DESK_NEXUS ? 7:d->menu==DESK_WINDOWS ? (d->count ? d->count:1):d->menu==DESK_POWER ? 3:2;
        if(code==1)d->menu=DESK_MENU_NONE;
        else if(code==0x150 || code==0x14d)d->selection=(d->selection+1)%count;
        else if(code==0x148 || code==0x14b)d->selection=(d->selection+count-1)%count;
        else if(code==0x1c)choose(d,d->selection,a);
    }
    return true;
}
void desk_clock(struct desktop *d,bool valid,uint32_t hour,uint32_t minute) { if(d) { d->clock_valid=valid && hour<24 && minute<60;d->hour=hour;d->minute=minute; } }
bool desk_background(void *ctx,struct gfx_context *c) {
    struct desktop *d=ctx;if(!d || !c)return false;
    uint32_t color=d->preferences.wallpaper==1 ? 0xff171b22:d->preferences.wallpaper==2 ? 0xff12191d:DESK_BACKGROUND;
    if(!gfx_gradient(c,(struct gfx_rect){0,0,d->width,d->height},color,d->preferences.wallpaper ? 0xff30343b:0xff181b20,true))return false;
    int32_t end=c->clip.y+(int32_t)c->clip.height;
    for(int32_t y=c->clip.y;y<end;++y) {
        int32_t x=(int32_t)d->width/3+y/3;uint32_t width=d->width/3;
        if(d->preferences.wallpaper==0) {
            /* Quiet metallic horizon: a thin curved seam, not a broad stripe. */
            int64_t distance=(int64_t)y-(int32_t)d->height/2;x=(int32_t)d->width*3/4+(int32_t)(distance*distance/(d->height*2));
            (void)gfx_fill_rect(c,(struct gfx_rect){x-12,y,24,1},0x034b5563);
            (void)gfx_fill_rect(c,(struct gfx_rect){x,y,1,1},0x165d6672);continue;
        }
        if(d->preferences.wallpaper==1) { int64_t v=(int64_t)y*2-d->height;x=(int32_t)d->width/2+(int32_t)(v*v/(d->height*3))-180;width=96; }
        (void)gfx_fill_rect(c,(struct gfx_rect){x,y,width,1},d->preferences.wallpaper==2 ? 0x102f414b:0x144e5967);
        if((y&7)==0)(void)gfx_fill_rect(c,(struct gfx_rect){x,y,width,1},0x06d6dce3);
    }
    return true;
}
static void paint_menu(struct desktop *d,struct gfx_context *c) {
    if(d->menu==DESK_MENU_NONE)return;
    struct gfx_rect r=menu_rect(d);size_t n=gfx_shadow_scratch(c,r,10,6,0,3);
    if(n && n<=sizeof d->shadow)(void)gfx_shadow(c,r,10,6,0,3,0x60000000,d->shadow,sizeof d->shadow);
    (void)gfx_round_rect(c,r,10,DESK_PANEL,true,true);(void)gfx_round_rect(c,r,10,DESK_BORDER,false,true);
    if(d->menu==DESK_CONFIRM) {
        text(c,(struct gfx_rect){r.x+12,r.y+12,r.width-24,28},d->confirmation==DESK_SHUTDOWN ? (d->locale ? "Shut down NexusOS?":"Desligar o NexusOS?"):(d->locale ? "Restart NexusOS?":"Reiniciar o NexusOS?"),DESK_TEXT);
        text(c,(struct gfx_rect){r.x+12,r.y+42,r.width-24,22},d->locale ? "Sync files before exit.":"Sincronizar antes de sair.",DESK_MUTED);
        for(unsigned int i=0;i<2;++i) { struct gfx_rect b={r.x+12+(int32_t)i*140,r.y+88,132,28};(void)gfx_round_rect(c,b,6,d->selection==i ? 0xff46515e:0xff2e3741,true,true);text(c,(struct gfx_rect){b.x+8,b.y,b.width-16,b.height},i ? (d->locale ? "Cancel":"Cancelar"):(d->locale ? "Confirm":"Confirmar"),DESK_TEXT); }
        return;
    }
    static const char *const power[2][3]={{"Desligar","Reiniciar","Cancelar"},{"Shut down","Restart","Cancel"}};
    uint32_t count=d->menu==DESK_NEXUS ? 7:d->menu==DESK_WINDOWS ? (d->count ? d->count:1):3;
    for(uint32_t i=0;i<count;++i) {
        struct gfx_rect row={r.x+4,r.y+4+(int32_t)i*24,r.width-8,24};if(d->selection==i)(void)gfx_round_rect(c,row,5,0xff394553,true,true);
        const char *s="";
        if(d->menu==DESK_NEXUS)s=i<4 ? desk_app_name(i,d->locale):i==4 ? (d->locale ? "Windows":"Janelas"):i==5 ? (d->locale ? "Power":"Energia"):(d->locale ? "Terminal":"Terminal");
        else if(d->menu==DESK_POWER)s=power[d->locale][i];
        else s=d->count ? d->windows[i].title:(d->locale ? "No open windows":"Nenhuma janela aberta");
        if(d->menu==DESK_WINDOWS && d->count)text(c,(struct gfx_rect){row.x+4,row.y,16,24},d->windows[i].minimized ? "_":d->focus==d->windows[i].id ? ">":"",DESK_ACCENT);
        text(c,(struct gfx_rect){row.x+20,row.y,row.width-24,24},s,DESK_TEXT);
    }
}
void desk_overlay(void *ctx,struct gfx_context *c) {
    struct desktop *d=ctx;if(!d || !c)return;
    (void)gfx_gradient(c,(struct gfx_rect){0,0,d->width,DESK_TOP},0xff191c21,0xff121418,true);
    (void)gfx_line(c,0,DESK_TOP-1,(int32_t)d->width-1,DESK_TOP-1,DESK_BORDER);
    text(c,(struct gfx_rect){12,0,80,24},"Nexus",DESK_TEXT);text(c,(struct gfx_rect){100,0,132,24},d->locale ? "Windows":"Janelas",DESK_TEXT);
    text(c,(struct gfx_rect){(int32_t)d->width-200,0,100,24},d->locale ? (d->layout ? "EN | ABNT2":"EN | US"):(d->layout ? "PT | ABNT2":"PT | US"),DESK_MUTED);
    char clock[6]="--:--";if(d->clock_valid) { clock[0]=(char)('0'+d->hour/10);clock[1]=(char)('0'+d->hour%10);clock[3]=(char)('0'+d->minute/10);clock[4]=(char)('0'+d->minute%10); }
    text(c,(struct gfx_rect){(int32_t)d->width-92,0,48,24},clock,DESK_TEXT);
    (void)gfx_circle(c,(int32_t)d->width-20,12,7,DESK_MUTED,false,true);(void)gfx_line(c,(int32_t)d->width-20,3,(int32_t)d->width-20,10,DESK_TEXT);
    struct gfx_rect dock=desk_dock(d);size_t bytes=gfx_shadow_scratch(c,dock,DESK_RADIUS,6,0,3);
    if(bytes && bytes<=sizeof d->shadow)(void)gfx_shadow(c,dock,DESK_RADIUS,6,0,3,0x70000000,d->shadow,sizeof d->shadow);
    (void)gfx_round_rect(c,dock,DESK_RADIUS,0xe6191c21,true,true);(void)gfx_round_rect(c,dock,DESK_RADIUS,0x80545c67,false,true);
    for(unsigned int i=0;i<DESK_APPS;++i) {
        struct gfx_rect icon=desk_icon(d,i);bool active=d->pids[i] && d->pids[i]==d->focus_pid;
        bool hovered=desk_hover(d)==(int)i;
        if(active || hovered)(void)gfx_round_rect(c,(struct gfx_rect){dock.x+14+(int32_t)i*68,dock.y+6,56,52},12,active ? 0x80586270:0x403f4753,true,true);
        struct gfx_surface source={d->originals[i],sizeof d->originals[i],40,40,160,GFX_ARGB8888};
        struct gfx_surface scaled={d->scaled,sizeof d->scaled,icon.width,icon.height,icon.width*4,GFX_ARGB8888};struct gfx_context target;
        if(gfx_context_init(&target,&scaled) && gfx_resize(&target,&source))(void)gfx_blit(c,icon.x,icon.y,&scaled,(struct gfx_rect){0,0,icon.width,icon.height},GFX_SOURCE_OVER);
        if(d->pids[i])(void)gfx_circle(c,dock.x+42+(int32_t)i*68,(int32_t)d->height-24,2,active ? DESK_TEXT:DESK_MUTED,true,true);
    }
    paint_menu(d,c);
}
