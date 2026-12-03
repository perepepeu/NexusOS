#include <desktop.h>
#include <settings.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static struct desktop desktop;
static uint8_t guarded[640*480*4+2];
static struct gfx_surface surface={guarded+1,sizeof guarded-2,640,480,2560,GFX_ARGB8888};
static struct gfx_context canvas;
static struct desk_action action;
static void click(int x,int y,bool background) { (void)desk_pointer(&desktop,x,y,1,background,desktop.last_time,&action);(void)desk_pointer(&desktop,x,y,0,background,desktop.last_time,&(struct desk_action){0}); }
static void key(uint32_t code,uint32_t modifiers) { assert(desk_key(&desktop,code,modifiers,true,&action)); }
static uint32_t pixel(int x,int y) { uint32_t p;assert(gfx_get_pixel(&surface,x,y,&p));return p; }
int main(void) {
    struct desktop_preferences prefs=desktop_defaults();assert(!desk_init(&desktop,639,480,&prefs,0));assert(desk_init(&desktop,640,480,&prefs,0));
    guarded[0]=guarded[sizeof guarded-1]=0xa5;assert(gfx_context_init(&canvas,&surface));
    assert(desk_background(&desktop,&canvas) && pixel(0,0)==DESK_BACKGROUND);uint32_t base=pixel(220,440);
    desk_overlay(&desktop,&canvas);assert(pixel(610,0)==0xff191c21);assert(pixel(220,440)!=base && (pixel(220,440)>>24)==255);
    struct gfx_rect dock=desk_dock(&desktop);assert(dock.x==176 && dock.y==394 && dock.width==288);
    struct gfx_rect icon=desk_icon(&desktop,0);assert(icon.x+20==218 && icon.width==40);
    (void)desk_pointer(&desktop,218,420,0,false,100,&action);assert(desk_hover(&desktop)==0);assert(desk_animating(&desktop));assert(desk_tick(&desktop,120000100));assert(desk_icon(&desktop,0).width==52);
    assert(!desk_tick(&desktop,1) && desk_icon(&desktop,0).width==52); /* rollback */
    (void)desk_pointer(&desktop,0,30,0,true,120000100,&action);assert(desk_hover(&desktop)==-1);assert(desk_tick(&desktop,240000100));assert(desk_icon(&desktop,0).width==40);
    click(218,420,false);assert(action.kind==DESK_LAUNCH && action.app==0);
    click(36,52,false);assert(action.kind==DESK_NOTHING);click(36,52,true);assert(action.kind==DESK_NOTHING);
    desk_program(&desktop,1,22);desk_program(&desktop,0,11);assert(desk_can_apply(&desktop,22) && !desk_can_apply(&desktop,11) && !desk_can_apply(&desktop,0));
    struct window_manager wm;assert(wm_init(&wm,(struct gfx_rect){0,24,640,388}));
    assert(wm_create(&wm,1,1,11,(struct gfx_rect){16,40,218,165},GFX_ICON_INFO,"Info",4));
    assert(wm_create(&wm,2,2,22,(struct gfx_rect){40,64,218,165},GFX_ICON_SETTINGS,"Appearance",10));
    assert(wm_create(&wm,3,3,33,(struct gfx_rect){64,88,218,165},GFX_ICON_FILE,"Notes",5));
    assert(wm_apply(&wm,0,2,WM_MINIMIZE,0,0));desk_refresh(&desktop,&wm);assert(desktop.count==3 && desktop.focus==3 && desktop.focus_pid==33);
    key(0xf,4);assert(action.kind==DESK_SELECT && action.window==1);assert(wm_apply(&wm,0,1,WM_FOCUS,0,0));desk_refresh(&desktop,&wm);
    key(0xf,4);assert(action.window==2);key(0xf,5);assert(action.window==3);
    click(120,12,false);assert(desktop.menu==DESK_WINDOWS);click(130,28+4+24+12,false);assert(action.kind==DESK_SELECT && action.window==2);
    key(1,2);assert(desktop.menu==DESK_NEXUS);key(0x150,0);key(0x1c,0);assert(action.kind==DESK_LAUNCH && action.app==1);
    click(620,12,false);assert(desktop.menu==DESK_POWER);click(500,44,false);assert(desktop.menu==DESK_CONFIRM && action.kind==DESK_NOTHING);
    key(1,0);assert(desktop.menu==DESK_MENU_NONE && action.kind==DESK_NOTHING);
    click(620,12,false);click(500,44,false);key(0x1c,0);assert(action.kind==DESK_SHUTDOWN);
    click(620,12,false);click(500,68,false);key(0x1c,0);assert(action.kind==DESK_REBOOT);
    click(620,12,false);assert(desktop.menu==DESK_POWER);desk_cancel_input(&desktop);assert(!desktop.left && !desktop.captured && desktop.menu==DESK_MENU_NONE);
    key(0x58,0);assert(action.kind==DESK_EXIT);
    for(uint32_t mode=0;mode<3;++mode) { prefs.wallpaper=mode;prefs.magnify=0;assert(desk_preferences(&desktop,&prefs,mode&1));assert(desk_background(&desktop,&canvas));assert(pixel(0,0)==(mode==0 ? DESK_BACKGROUND:mode==1 ? 0xff171b22:0xff12191d));desk_clock(&desktop,true,23,59);desk_overlay(&desktop,&canvas); }
    assert(!strcmp(desk_app_name(0,0),"Informações") && !strcmp(desk_app_name(0,1),"System info"));
    desk_clock(&desktop,false,99,99);assert(!desktop.clock_valid);desk_clock(&desktop,true,24,0);assert(!desktop.clock_valid);
    struct terminal_settings settings,out;settings_defaults(&settings);char record[2048];size_t n=settings_encode(&settings,record,sizeof record);assert(n && !strstr(record,"desktop_"));
    assert(settings_decode(&out,record,n) && !memcmp(&out.desktop,&settings.desktop,sizeof prefs));
    settings.desktop=(struct desktop_preferences){2,0,5000,0};settings.locale=LOCALE_EN_US;n=settings_encode(&settings,record,sizeof record);assert(n && strstr(record,"desktop_wallpaper=2"));
    assert(settings_decode(&out,record,n) && !memcmp(&out.desktop,&settings.desktop,sizeof prefs) && out.locale==LOCALE_EN_US);
    for(size_t i=0;i<n;++i) { record[i]^=1;assert(!settings_decode(&out,record,n));record[i]^=1; }
    char *line=strstr(record,"desktop_magnify=0\n");assert(line);memmove(line,line+18,strlen(line+18)+1); /* drop an optional member */
    char *sum=strstr(record,"checksum=");assert(sum);uint32_t checksum=settings_hash(record,(size_t)(sum-record));(void)sprintf(sum,"checksum=%08x\n",checksum);assert(!settings_decode(&out,record,strlen(record)));
    settings.desktop.duration_ms=5001;assert(!settings_encode(&settings,record,sizeof record));
    for(unsigned int i=0;i<2000;++i) { int32_t x=i&1 ? INT32_MIN:INT32_MAX;(void)desk_pointer(&desktop,x,-123,0,true,300000000+i,&action);assert(!desk_can_apply(&desktop,100+i)); }
    assert(guarded[0]==0xa5 && guarded[sizeof guarded-1]==0xa5);
    puts("OK: desktop palette/wallpapers/alpha pixels, centered Dock/magnification/rollback, app ownership, menus/power confirmation, window lists/Alt-Tab/minimized IDs, clock/languages, legacy/new preference checksum and bounds.");
}
