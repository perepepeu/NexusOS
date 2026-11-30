#ifndef NEXUS_GRAPHICS_RESOURCES_H
#define NEXUS_GRAPHICS_RESOURCES_H
#include <graphics_text.h>
#include <graphics_icons.h>
#include <i18n.h>
enum gfx_control { GFX_CONTROL_BUTTON,GFX_CONTROL_CHECKBOX,GFX_CONTROL_RADIO,GFX_CONTROL_TOGGLE,GFX_CONTROL_COUNT };
enum { GFX_CONTROL_HOVER=1,GFX_CONTROL_PRESSED=2,GFX_CONTROL_DISABLED=4,GFX_CONTROL_FOCUSED=8,GFX_CONTROL_CHECKED=16 };
enum gfx_ui_label { GFX_UI_OK,GFX_UI_CANCEL,GFX_UI_OPEN,GFX_UI_CLOSE,GFX_UI_BACK,GFX_UI_NEXT,GFX_UI_LOADING,GFX_UI_RESOURCES,GFX_UI_LABEL_COUNT };
const struct bitmap_font *gfx_ui_font(void);
const char *gfx_ui_label(enum gfx_ui_label,enum locale_id);
/* Original 24x24 symbols and paint-only control resources: no input/focus/widget
 * behavior, windows or allocation. Labels are borrowed bounded UTF-8. */
bool gfx_control_draw(struct gfx_context *,enum gfx_control,struct gfx_rect,unsigned int flags,const struct bitmap_font *,const char *label,size_t bytes);
#endif
