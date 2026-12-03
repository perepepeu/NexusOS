#ifndef NEXUS_DESKTOP_H
#define NEXUS_DESKTOP_H
#include <window_manager.h>
#include <animation.h>
#include <desktop_abi.h>
#include <ui_style.h>
enum { DESK_APPS=4,DESK_TOP=24,DESK_BOTTOM=96,DESK_ICON=40,DESK_RADIUS=16 };
enum desk_menu { DESK_MENU_NONE,DESK_NEXUS,DESK_WINDOWS,DESK_POWER,DESK_CONFIRM };
enum desk_action_kind { DESK_NOTHING,DESK_LAUNCH,DESK_SELECT,DESK_EXIT,DESK_SHUTDOWN,DESK_REBOOT };
struct desk_action { enum desk_action_kind kind;uint32_t app;uint64_t window; };
struct desk_window { uint64_t id,pid;bool minimized;char title[WM_TITLE_MAX+1]; };
struct desktop {
    uint32_t width,height,locale,layout;struct desktop_preferences preferences;
    uint64_t pids[DESK_APPS],focus_pid,focus,last_time;
    struct desk_window windows[WM_MAX];uint32_t count;
    struct animation magnify[DESK_APPS];uint32_t icon_size[DESK_APPS];
    enum desk_menu menu;enum desk_action_kind confirmation;uint32_t selection;
    int32_t x,y;bool left,captured,clock_valid;uint32_t hour,minute;
    uint8_t originals[DESK_APPS][DESK_ICON*DESK_ICON*4],scaled[56*56*4],shadow[160*1024];
};
/* Shared graphite tokens; the console retains its own configured font/theme. */
#define DESK_BACKGROUND UI_BACKGROUND
#define DESK_PANEL UI_WINDOW
#define DESK_TEXT UI_TEXT
#define DESK_MUTED UI_MUTED
#define DESK_ACCENT UI_TEXT
#define DESK_BORDER UI_BORDER
bool desk_init(struct desktop *,uint32_t,uint32_t,const struct desktop_preferences *,uint32_t locale);
void desk_refresh(struct desktop *,const struct window_manager *);
bool desk_preferences(struct desktop *,const struct desktop_preferences *,uint32_t locale);
void desk_program(struct desktop *,uint32_t,uint64_t pid);
int desk_program_for_pid(const struct desktop *,uint64_t);
bool desk_can_apply(const struct desktop *,uint64_t pid);
struct gfx_rect desk_dock(const struct desktop *);
struct gfx_rect desk_icon(const struct desktop *,uint32_t);
int desk_hover(const struct desktop *);
struct gfx_rect desk_popup(const struct desktop *);
bool desk_tick(struct desktop *,uint64_t);
bool desk_animating(const struct desktop *);
bool desk_pointer(struct desktop *,int32_t,int32_t,uint8_t,bool background,uint64_t,struct desk_action *);
bool desk_key(struct desktop *,uint32_t code,uint32_t modifiers,bool pressed,struct desk_action *);
void desk_cancel_input(struct desktop *);
void desk_clock(struct desktop *,bool valid,uint32_t hour,uint32_t minute);
bool desk_background(void *,struct gfx_context *);
void desk_overlay(void *,struct gfx_context *);
const char *desk_app_name(uint32_t app,uint32_t locale);
#endif
