#ifndef NEXUS_GRAPHICS2D_H
#define NEXUS_GRAPHICS2D_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Borrowed CPU memory. No allocation, display access, locks or user mappings.
 * Colors are straight (not premultiplied) 0xAARRGGBB. Byte layout is explicit.
 * Caller guarantees valid storage/lifetime and exclusive writes. */
enum gfx_format { GFX_XRGB8888, GFX_XBGR8888, GFX_ARGB8888, GFX_ABGR8888 };
enum { GFX_MAX_DIMENSION = 8192, GFX_MAX_BLUR = 64 };
struct gfx_surface {
    uint8_t *pixels;
    size_t bytes, width, height, pitch;
    enum gfx_format format;
};
struct gfx_rect { int32_t x, y; uint32_t width, height; };
struct gfx_context { struct gfx_surface surface; struct gfx_rect clip; };
enum gfx_blend { GFX_COPY, GFX_SOURCE_OVER };
struct text_surface;
/* Optional bridge to the existing text renderer; only full 8-bit RGB/BGR XRGB. */
bool gfx_surface_from_text(struct gfx_surface *, const struct text_surface *);

bool gfx_surface_valid(const struct gfx_surface *);
bool gfx_context_init(struct gfx_context *, const struct gfx_surface *);
bool gfx_set_clip(struct gfx_context *, struct gfx_rect); /* Absolute, intersect surface. */
bool gfx_get_pixel(const struct gfx_surface *, int32_t, int32_t, uint32_t *);
bool gfx_put_pixel(struct gfx_context *, int32_t, int32_t, uint32_t);
bool gfx_clear(struct gfx_context *, uint32_t); /* Replace clipped pixels, including alpha. */
bool gfx_fill_rect(struct gfx_context *, struct gfx_rect, uint32_t);
bool gfx_rect_outline(struct gfx_context *, struct gfx_rect, uint32_t);
bool gfx_line(struct gfx_context *, int32_t, int32_t, int32_t, int32_t, uint32_t);
bool gfx_ellipse(struct gfx_context *, struct gfx_rect, uint32_t, bool filled, bool antialias);
bool gfx_circle(struct gfx_context *, int32_t, int32_t, uint32_t radius, uint32_t, bool filled, bool antialias);
bool gfx_round_rect(struct gfx_context *, struct gfx_rect, uint32_t radius, uint32_t, bool filled, bool antialias);
bool gfx_gradient(struct gfx_context *, struct gfx_rect, uint32_t start, uint32_t end, bool vertical);
/* COPY supports overlapping buffers only with equal format and pitch (memmove).
 * Alpha blits and resize require disjoint storage; fail before writing otherwise. */
bool gfx_blit(struct gfx_context *, int32_t, int32_t, const struct gfx_surface *, struct gfx_rect, enum gfx_blend);
bool gfx_resize(struct gfx_context *, const struct gfx_surface *); /* Nearest neighbor, COPY into supplied destination. */
/* Two byte-mask planes, supplied by caller, disjoint from destination.
 * Query returns 0 for invalid/empty shadow; no allocation or hidden cache. */
size_t gfx_shadow_scratch(const struct gfx_context *, struct gfx_rect, uint32_t radius, uint32_t blur, int32_t dx, int32_t dy);
bool gfx_shadow(struct gfx_context *, struct gfx_rect, uint32_t radius, uint32_t blur, int32_t dx, int32_t dy, uint32_t, void *, size_t);
#endif
