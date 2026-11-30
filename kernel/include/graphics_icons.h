#ifndef NEXUS_GRAPHICS_ICONS_H
#define NEXUS_GRAPHICS_ICONS_H
#include <graphics2d.h>
enum gfx_icon { GFX_ICON_HOME,GFX_ICON_FOLDER,GFX_ICON_FILE,GFX_ICON_TERMINAL,GFX_ICON_SETTINGS,GFX_ICON_CLOSE,
    GFX_ICON_CHECK,GFX_ICON_BACK,GFX_ICON_NEXT,GFX_ICON_DOWN,GFX_ICON_INFO,GFX_ICON_WARNING,GFX_ICON_COUNT };
bool gfx_icon_raster(enum gfx_icon,uint32_t color,const struct gfx_surface *);
bool gfx_icon_draw(struct gfx_context *,enum gfx_icon,int32_t,int32_t,uint32_t color);
#endif
