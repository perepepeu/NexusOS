#include <video.h>
bool video_mode_valid(const struct video_mode *mode) {
    if(!mode || mode->bpp!=32 || !renderer_surface_valid(&mode->surface))return false;
    const struct text_surface *s=&mode->surface;
    return !((uintptr_t)s->pixels&3) && !(s->pitch&3) && (uintptr_t)s->pixels<=UINTPTR_MAX-s->pitch*s->height;
}
