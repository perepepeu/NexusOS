#ifndef NEXUS_FONT_H
#define NEXUS_FONT_H
#include <stdint.h>
#include <stddef.h>
enum { FONT_WIDTH=8, FONT_HEIGHT=16 };
const uint8_t *font_bitmap(uint32_t codepoint);
size_t font_glyph_count(void);
#endif
