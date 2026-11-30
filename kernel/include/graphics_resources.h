#ifndef NEXUS_GRAPHICS_RESOURCES_H
#define NEXUS_GRAPHICS_RESOURCES_H
#include <graphics_text.h>
#include <i18n.h>
enum gfx_icon { GFX_ICON_HOME,GFX_ICON_FOLDER,GFX_ICON_FILE,GFX_ICON_TERMINAL,GFX_ICON_SETTINGS,GFX_ICON_CLOSE,
    GFX_ICON_CHECK,GFX_ICON_BACK,GFX_ICON_NEXT,GFX_ICON_DOWN,GFX_ICON_INFO,GFX_ICON_WARNING,GFX_ICON_COUNT };
enum gfx_control { GFX_CONTROL_BUTTON,GFX_CONTROL_CHECKBOX,GFX_CONTROL_RADIO,GFX_CONTROL_TOGGLE,GFX_CONTROL_COUNT };
enum { GFX_CONTROL_HOVER=1,GFX_CONTROL_PRESSED=2,GFX_CONTROL_DISABLED=4,GFX_CONTROL_FOCUSED=8,GFX_CONTROL_CHECKED=16 };
enum gfx_ui_label { GFX_UI_OK,GFX_UI_CANCEL,GFX_UI_OPEN,GFX_UI_CLOSE,GFX_UI_BACK,GFX_UI_NEXT,GFX_UI_LOADING,GFX_UI_RESOURCES,GFX_UI_LABEL_COUNT };
const struct bitmap_font *gfx_ui_font(void);
const char *gfx_ui_label(enum gfx_ui_label,enum locale_id);
/* Original 24x24 symbols and paint-only control resources: no input/focus/widget
 * behavior, windows or allocation. Labels are borrowed bounded UTF-8. */
bool gfx_icon_raster(enum gfx_icon,uint32_t color,const struct gfx_surface *);
bool gfx_icon_draw(struct gfx_context *,enum gfx_icon,int32_t,int32_t,uint32_t color);
bool gfx_control_draw(struct gfx_context *,enum gfx_control,struct gfx_rect,unsigned int flags,const struct bitmap_font *,const char *label,size_t bytes);
#endif
