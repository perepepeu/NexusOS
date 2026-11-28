#include <font.h>
/* Original Terminus 4.49.1 8x16 normal bitmaps. See fonts/terminus/OFL.txt. */
struct font_glyph { uint32_t codepoint; uint8_t rows[FONT_HEIGHT]; };
#include <terminus_font.inc>
size_t font_glyph_count(void) { return sizeof font_glyphs/sizeof *font_glyphs; }
const struct bitmap_font *font_builtin(void) {
    static const struct bitmap_font font={.width=8,.height=16,.count=sizeof font_glyphs/sizeof *font_glyphs,.stride=1,.glyph_bytes=16,.builtin=true};
    return &font;
}
bool font_builtin_present(uint32_t c) {
    size_t low=0,high=font_glyph_count();
    while(low<high) { size_t middle=low+(high-low)/2; if(font_glyphs[middle].codepoint<c) low=middle+1; else high=middle; }
    return low<font_glyph_count() && font_glyphs[low].codepoint==c;
}
const uint8_t *font_bitmap(uint32_t codepoint) {
    size_t low=0,high=font_glyph_count();
    while(low<high) {
        size_t middle=low+(high-low)/2;
        if(font_glyphs[middle].codepoint<codepoint) low=middle+1; else high=middle;
    }
    if(low<font_glyph_count() && font_glyphs[low].codepoint==codepoint) return font_glyphs[low].rows;
    static const uint8_t missing[FONT_HEIGHT]={0,0,0x7e,0x42,0x42,0x42,0x42,0x42,0x42,0x42,0x42,0x42,0x42,0x7e,0,0};
    return missing;
}
