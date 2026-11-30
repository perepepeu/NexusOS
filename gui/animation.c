#include <animation.h>
static int64_t lerp(int64_t a,int64_t b,uint32_t p) { return a+(b-a)*(int64_t)p/65536; }
uint32_t anim_ease(uint32_t p,enum anim_curve curve) {
    if (p>65536) p=65536;
    uint64_t square=(uint64_t)p*p/65536;
    if (curve==ANIM_EASE_IN) return (uint32_t)square;
    if (curve==ANIM_EASE_OUT) { uint64_t a=65536-p;return 65536-(uint32_t)(a*a/65536); }
    if (curve==ANIM_SMOOTH) return (uint32_t)(3*square-2*square*p/65536);
    return p;
}
bool anim_start(struct animation *a,enum anim_kind kind,struct anim_pose from,struct anim_pose to,uint64_t now,unsigned int ms,enum anim_curve curve) {
    if (!a || kind>ANIM_RESTORE || kind<ANIM_GEOMETRY || curve<ANIM_LINEAR || curve>ANIM_SMOOTH || ms>5000 ||
            !from.rect.width || !from.rect.height || !to.rect.width || !to.rect.height || from.rect.width>8192 || from.rect.height>8192 || to.rect.width>8192 || to.rect.height>8192 || from.opacity>255 || to.opacity>255) return false;
    *a=(struct animation){.from=from,.to=to,.start=now,.last=now,.duration=(uint64_t)ms*1000000,.curve=curve,.kind=kind,.active=ms!=0};
    if (!ms) a->progress=65536;
    return true;
}
struct anim_pose anim_sample(struct animation *a,uint64_t now) {
    if (!a) return (struct anim_pose){0};
    if (!a->active) return a->to;
    if (now<a->last) now=a->last;
    a->last=now;uint64_t elapsed=now-a->start;
    a->progress=elapsed>=a->duration ? 65536:(uint32_t)(elapsed*65536/a->duration);
    if (a->progress==65536) a->active=false;
    uint32_t p=anim_ease(a->progress,a->curve);
    return (struct anim_pose){.rect={(int32_t)lerp(a->from.rect.x,a->to.rect.x,p),(int32_t)lerp(a->from.rect.y,a->to.rect.y,p),
        (uint32_t)lerp(a->from.rect.width,a->to.rect.width,p),(uint32_t)lerp(a->from.rect.height,a->to.rect.height,p)},.opacity=(uint32_t)lerp(a->from.opacity,a->to.opacity,p)};
}
void anim_finish(struct animation *a) { if (a) { a->active=false;a->progress=65536; } }
bool anim_mesh(const struct gfx_rect *r,const struct gfx_rect *d,uint32_t p,uint32_t v,bool horizontal,int64_t *primary,int64_t *cross,int64_t *span) {
    if (!r || !d || !primary || !cross || !span || p>65536 || v>65536 || !r->width || !r->height || !d->width || !d->height) return false;
    int64_t start=horizontal ? r->x:r->y,target=horizontal ? d->x:d->y;
    int64_t length=horizontal ? r->width:r->height,dl=horizontal ? d->width:d->height;
    bool forward=target>=start+length;
    if (!forward && target+dl>start) return false; /* Intersecting icon: safe affine fallback. */
    int64_t wave=(int64_t)p*2-(forward ? 65536-v:v);
    uint32_t f=anim_ease(wave<0 ? 0:wave>65536 ? 65536:(uint32_t)wave,ANIM_SMOOTH);
    *primary=lerp(start*65536+length*v,target*65536+dl*v,f);
    *cross=lerp((int64_t)(horizontal ? r->y:r->x)*65536,(int64_t)(horizontal ? d->y:d->x)*65536,f);
    *span=lerp((int64_t)(horizontal ? r->height:r->width)*65536,(int64_t)(horizontal ? d->height:d->width)*65536,f);
    return true;
}
