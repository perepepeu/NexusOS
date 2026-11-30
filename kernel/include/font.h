#ifndef NEXUS_FONT_H
#define NEXUS_FONT_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
enum { FONT_WIDTH=8, FONT_HEIGHT=16 };
const uint8_t *font_bitmap(uint32_t codepoint);
size_t font_glyph_count(void);
enum font_result { FONT_OK,FONT_ARGUMENT,FONT_FORMAT,FONT_TRUNCATED,FONT_UNICODE,FONT_LIMIT,FONT_MEMORY,FONT_IO };
enum { FONT_FILE_MAX=4*1024*1024, FONT_ALIASES_MAX=131072 };
struct font_alias { uint32_t codepoint,glyph; };
struct bitmap_font {
    const uint8_t *file,*bitmaps,*unicode;
    size_t file_bytes,unicode_bytes,alias_count;
    uint32_t width,height,count,glyph_bytes,stride;
    const struct font_alias *index;
    bool builtin,sequences;
};
struct glyph_bitmap { const uint8_t *bytes; unsigned int width,height,stride; bool present; };
const struct bitmap_font *font_builtin(void);
struct glyph_bitmap font_get(const struct bitmap_font *,uint32_t);
struct glyph_bitmap font_sequence(const struct bitmap_font *,const char *,size_t);
enum font_result psf2_open(struct bitmap_font *,const void *,size_t);
enum font_result psf2_index(struct bitmap_font *,struct font_alias *,size_t);
#endif
