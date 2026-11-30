#ifndef NEXUS_GRAPHICS_CURSOR_H
#define NEXUS_GRAPHICS_CURSOR_H
#include <graphics2d.h>
#include <mouse.h>
enum { GFX_CURSOR_SIZE=24, GFX_CURSOR_BYTES=24*24*4 };
#define GFX_CURSOR_WAIT_NS 100000000ull
enum gfx_cursor_shape { GFX_CURSOR_ARROW,GFX_CURSOR_TEXT,GFX_CURSOR_RESIZE_H,GFX_CURSOR_RESIZE_V,
    GFX_CURSOR_RESIZE_NW_SE,GFX_CURSOR_RESIZE_NE_SW,GFX_CURSOR_WAIT,GFX_CURSOR_SHAPES };
/* Logical position is the hotspot, not the image origin. No allocation/locks. */
struct gfx_cursor {
    uint32_t width,height;
    int32_t x,y;
    enum gfx_cursor_shape shape;
    uint8_t hotspot_x,hotspot_y,buttons,phase;
    bool visible;
};
bool gfx_cursor_valid(const struct gfx_cursor *);
bool gfx_cursor_init(struct gfx_cursor *,uint32_t,uint32_t);
bool gfx_cursor_move(struct gfx_cursor *,int32_t,int32_t,uint8_t buttons);
bool gfx_cursor_mouse(struct gfx_cursor *,const struct mouse_event *);
bool gfx_cursor_style(struct gfx_cursor *,enum gfx_cursor_shape);
bool gfx_cursor_hotspot(struct gfx_cursor *,unsigned int,unsigned int);
bool gfx_cursor_show(struct gfx_cursor *,bool);
bool gfx_cursor_same_visual(const struct gfx_cursor *,const struct gfx_cursor *);
struct gfx_rect gfx_cursor_bounds(const struct gfx_cursor *);
/* Original NexusOS shapes; destination must be 24x24 ARGB or ABGR. */
bool gfx_cursor_raster(enum gfx_cursor_shape,unsigned int phase,const struct gfx_surface *);
/* Destination clip preserved; temporary sprite is a fixed 2304-byte stack buffer. */
bool gfx_cursor_draw(struct gfx_context *,const struct gfx_cursor *);
#endif
