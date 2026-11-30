#ifndef NEXUS_GRAPHICS_TEXT_H
#define NEXUS_GRAPHICS_TEXT_H
#include <graphics2d.h>
#include <renderer.h>
enum { GFX_TEXT_MAX_BYTES=16384,GFX_TEXT_MAX_LINES=1024 };
enum gfx_text_horizontal { GFX_TEXT_LEFT,GFX_TEXT_CENTER,GFX_TEXT_RIGHT };
enum gfx_text_vertical { GFX_TEXT_TOP,GFX_TEXT_MIDDLE,GFX_TEXT_BOTTOM };
enum gfx_text_wrap { GFX_TEXT_NO_WRAP,GFX_TEXT_WRAP_GRAPHEME,GFX_TEXT_WRAP_WORD };
struct gfx_text_options {
    struct text_style style; /* Same spacing/scaling; colors here are straight ARGB. */
    enum gfx_text_horizontal horizontal;enum gfx_text_vertical vertical;enum gfx_text_wrap wrap;
    bool background;
};
struct gfx_text_metrics { size_t width,height,lines,clusters; };
struct gfx_text_options gfx_text_defaults(void);
/* Font must be builtin or immutable validated psf2_open/psf2_index view.
 * No ownership transfer; all input validated before any drawing. */
bool gfx_text_measure(const struct bitmap_font *,const struct gfx_text_options *,const char *,size_t,size_t wrap_width,struct gfx_text_metrics *);
bool gfx_text_draw(struct gfx_context *,struct gfx_rect,const struct bitmap_font *,const struct gfx_text_options *,const char *,size_t,struct gfx_text_metrics *);
#endif
