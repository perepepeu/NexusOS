#ifndef NEXUS_UI_STYLE_H
#define NEXUS_UI_STYLE_H
#include <graphics2d.h>
/* Shared graphite palette and spacing. Alpha atlas never changes terminal fonts. */
#define UI_BACKGROUND 0xff0b0d10u
#define UI_WINDOW 0xff191c21u
#define UI_CONTROL 0xff292d33u
#define UI_TEXT 0xffe8ecf2u
#define UI_MUTED 0xff9ca3afu
#define UI_BORDER 0xff383e46u
#define UI_METAL 0xff69717du
enum { UI_SPACE=4, UI_BODY=14, UI_HEADING=20 };
uint32_t ui_text_width(const char *,unsigned int size);
void ui_text(struct gfx_context *,struct gfx_rect,const char *,uint32_t,unsigned int size,bool center);
size_t ui_font_bytes(void);
#endif
