#include <graphics2d.h>
#include <renderer.h>

bool gfx_surface_from_text(struct gfx_surface *out, const struct text_surface *text) {
    if (!out || !renderer_surface_valid(text) || text->rm!=8 || text->gm!=8 || text->bm!=8 || text->gs!=8) return false;
    enum gfx_format format;
    if (text->rs==16 && text->bs==0) format=GFX_XRGB8888;
    else if (text->rs==0 && text->bs==16) format=GFX_XBGR8888;
    else return false;
    struct gfx_surface surface={text->pixels,text->bytes,text->width,text->height,text->pitch,format};
    if (!gfx_surface_valid(&surface)) return false;
    *out=surface;return true;
}
