#ifndef NEXUS_CONSOLE_H
#define NEXUS_CONSOLE_H

#include <stdbool.h>
#include <stddef.h>
#include <video.h>
#include <renderer.h>

bool console_init(const struct video_mode *mode);
struct console_info { uint64_t width, height, pitch; uint16_t bpp; uint8_t rm,rs,gm,gs,bm,bs; };
bool console_info(struct console_info *out);
size_t console_columns(void); /* 80 columns when only the serial console exists. */
/* Nonblocking input drain, called with IRQs masked. Must not render or yield. */
void console_set_input_poll(void (*)(void));
void console_write(const char *text);
void console_write_n(const char *text, size_t bytes);
/* Preserve logical scrollback while another task owns the framebuffer. */
void console_set_graphics(bool active);
void console_clear(void);
void console_input(const char *prompt, const char *line, unsigned int cursor);
void console_commit_input(const char *,const char *);
bool console_configure(const struct bitmap_font *,const struct text_style *);
const struct bitmap_font *console_font(void);
struct text_style console_style(void);
void console_scrollback(int lines);
void console_scrollback_end(void);
size_t console_scrollback_offset(void);
size_t console_scrollback_copy(char *,size_t);

#endif
