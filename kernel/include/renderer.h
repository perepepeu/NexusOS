#ifndef NEXUS_RENDERER_H
#define NEXUS_RENDERER_H
#include <font.h>
struct text_surface { uint8_t *pixels; size_t bytes,width,height,pitch; uint8_t rm,rs,gm,gs,bm,bs; };
struct text_style { uint32_t foreground,background; unsigned int scale,hspace,vspace; };
bool renderer_surface_valid(const struct text_surface *);
size_t renderer_cell_width(const struct bitmap_font *,const struct text_style *);
size_t renderer_cell_height(const struct bitmap_font *,const struct text_style *);
void renderer_fill(const struct text_surface *,size_t,size_t,size_t,size_t,uint32_t);
void renderer_cluster(const struct text_surface *,const struct bitmap_font *,const struct text_style *,size_t,size_t,const char *,size_t);
/* Shared cluster shaping; caller supplies validated font view and bounded UTF-8.
 * Callback receives sequence/base/mark glyphs, preserving legacy fallbacks. */
typedef void (*renderer_glyph_sink)(void *,const struct glyph_bitmap *,bool mark);
void renderer_cluster_glyphs(const struct bitmap_font *,const char *,size_t,renderer_glyph_sink,void *);
#endif
