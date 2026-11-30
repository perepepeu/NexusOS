#ifndef NEXUS_GRAPHICS_ASSETS_H
#define NEXUS_GRAPHICS_ASSETS_H
#include <graphics2d.h>
#include <font.h>
enum gfx_asset_result { GFX_ASSET_OK,GFX_ASSET_ARGUMENT,GFX_ASSET_FORMAT,GFX_ASSET_UNSUPPORTED,GFX_ASSET_LIMIT,GFX_ASSET_TRUNCATED,GFX_ASSET_MEMORY,GFX_ASSET_IO };
enum { GFX_BMP_MAX_DIMENSION=2048,GFX_BMP_MAX_DECODED=16*1024*1024,GFX_BMP_MAX_FILE=20*1024*1024 };
/* Allocator returns unique writable storage aligned at least to 16 bytes. */
struct gfx_asset_memory { void *(*allocate)(void *,size_t);void (*release)(void *,void *); };
/* Local file stream abstraction; read must report 0..requested bytes.
 * Callbacks/resources stay in one owner context/PID; no IRQ use. */
struct gfx_asset_files {
    bool (*open)(void *,const char *,uint64_t *handle,size_t *bytes);
    bool (*read)(void *,uint64_t,void *,size_t,size_t *);
    bool (*close)(void *,uint64_t);
};
struct gfx_font_resource { struct bitmap_font font;void *data;struct font_alias *aliases;struct gfx_asset_memory memory;void *context; };
struct gfx_image_resource { struct gfx_surface surface;struct gfx_asset_memory memory;void *context; };
struct gfx_bmp_view { const uint8_t *pixels;size_t width,height,stride,bytes_per_pixel;bool top_down; };
enum gfx_asset_result gfx_bmp_open(struct gfx_bmp_view *,const void *,size_t);
/* Zero initialize resources; failure leaves them unchanged. Immutable source
 * font bytes are copied/owned; BMP source is borrowed only during decoding. */
enum gfx_asset_result gfx_font_open_memory(struct gfx_font_resource *,const void *,size_t,const struct gfx_asset_memory *,void *);
enum gfx_asset_result gfx_image_open_memory(struct gfx_image_resource *,const void *,size_t,const struct gfx_asset_memory *,void *);
enum gfx_asset_result gfx_font_load(struct gfx_font_resource *,const char *,const struct gfx_asset_memory *,const struct gfx_asset_files *,void *);
enum gfx_asset_result gfx_image_load(struct gfx_image_resource *,const char *,const struct gfx_asset_memory *,const struct gfx_asset_files *,void *);
void gfx_font_release(struct gfx_font_resource *);
void gfx_image_release(struct gfx_image_resource *);
/* Native adapters; do not change console font, locale, cwd or output. */
enum gfx_asset_result gfx_font_load_vfs(struct gfx_font_resource *,const char *);
enum gfx_asset_result gfx_image_load_vfs(struct gfx_image_resource *,const char *);
#endif
