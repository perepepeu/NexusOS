#ifndef NEXUS_ANIMATION_H
#define NEXUS_ANIMATION_H
#include <graphics2d.h>
enum anim_curve { ANIM_LINEAR,ANIM_EASE_IN,ANIM_EASE_OUT,ANIM_SMOOTH };
enum anim_kind { ANIM_GEOMETRY,ANIM_OPEN,ANIM_CLOSE,ANIM_MINIMIZE,ANIM_RESTORE };
struct anim_pose { struct gfx_rect rect;uint32_t opacity; };
struct animation {
    struct anim_pose from,to;
    uint64_t start,last,duration;
    uint32_t progress;
    enum anim_curve curve;enum anim_kind kind;
    bool active;
};
bool anim_start(struct animation *,enum anim_kind,struct anim_pose,struct anim_pose,uint64_t now,unsigned int duration_ms,enum anim_curve);
struct anim_pose anim_sample(struct animation *,uint64_t now);
void anim_finish(struct animation *);
uint32_t anim_ease(uint32_t q16,enum anim_curve);
/* Position/width of an original Genie mesh row/column, all Q16. The source
 * endpoint is the full window; target is the actual icon rectangle. */
bool anim_mesh(const struct gfx_rect *,const struct gfx_rect *,uint32_t collapse,uint32_t v,bool horizontal,int64_t *primary,int64_t *cross,int64_t *span);
#endif
