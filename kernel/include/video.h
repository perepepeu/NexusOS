#ifndef NEXUS_VIDEO_H
#define NEXUS_VIDEO_H
#include <renderer.h>
/* Logical mode copied by consumers; independent of any boot protocol. */
struct video_mode { struct text_surface surface;uint16_t bpp; };
bool video_mode_valid(const struct video_mode *);
#endif
