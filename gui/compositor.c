#include <compositor.h>
#include <runtime.h>
static struct comp_node *node(struct compositor *c,uint64_t id) { for (unsigned int i=0;i<COMP_NODES;++i) if (c->nodes[i].used && c->nodes[i].window.id==id) return &c->nodes[i];return NULL; }
const struct comp_node *comp_find(const struct compositor *c,uint64_t id) { return c ? node((struct compositor *)c,id):NULL; }
static uint64_t clock_now(struct compositor *c,uint64_t now) { if (now<c->last_time) { ++c->stats.clock_rollbacks;return c->last_time; }c->last_time=now;return now; }
static struct gfx_rect clip(struct compositor *c,struct gfx_rect r) {
    int64_t x=r.x,y=r.y,x1=x+r.width,y1=y+r.height;if (x<0) x=0;if (y<0) y=0;if (x1>c->width) x1=c->width;if (y1>c->height) y1=c->height;
    return x<x1 && y<y1 ? (struct gfx_rect){(int32_t)x,(int32_t)y,(uint32_t)(x1-x),(uint32_t)(y1-y)}:(struct gfx_rect){0};
}
static void damage(struct compositor *c,struct gfx_rect r) {
    r=clip(c,r);if (!r.width || !r.height) return;
    for (unsigned int i=0;i<c->damage_count;++i) {
        struct gfx_rect *a=&c->damage[i];
        if ((int64_t)r.x<=(int64_t)a->x+a->width && (int64_t)a->x<=(int64_t)r.x+r.width && (int64_t)r.y<=(int64_t)a->y+a->height && (int64_t)a->y<=(int64_t)r.y+r.height) {
            int32_t x=r.x<a->x ? r.x:a->x,y=r.y<a->y ? r.y:a->y;
            int64_t x1=(int64_t)r.x+r.width>(int64_t)a->x+a->width ? (int64_t)r.x+r.width:(int64_t)a->x+a->width;
            int64_t y1=(int64_t)r.y+r.height>(int64_t)a->y+a->height ? (int64_t)r.y+r.height:(int64_t)a->y+a->height;
            r=(struct gfx_rect){x,y,(uint32_t)(x1-x),(uint32_t)(y1-y)};
            c->damage[i]=c->damage[--c->damage_count];i=(unsigned int)-1;
        }
    }
    if (c->damage_count==32) { c->damage_count=1;c->damage[0]=(struct gfx_rect){0,0,c->width,c->height};return; }
    c->damage[c->damage_count++]=r;
}
static struct gfx_rect bounds(struct comp_node *n) {
    struct gfx_rect r=n->pose.rect;
    if (n->animation.active && !n->simple && n->animation.kind!=ANIM_GEOMETRY) {
        int32_t x=n->full.x<n->dock.x ? n->full.x:n->dock.x,y=n->full.y<n->dock.y ? n->full.y:n->dock.y;
        int64_t x1=(int64_t)n->full.x+n->full.width>(int64_t)n->dock.x+n->dock.width ? (int64_t)n->full.x+n->full.width:(int64_t)n->dock.x+n->dock.width;
        int64_t y1=(int64_t)n->full.y+n->full.height>(int64_t)n->dock.y+n->dock.height ? (int64_t)n->full.y+n->full.height:(int64_t)n->dock.y+n->dock.height;
        r=(struct gfx_rect){x,y,(uint32_t)(x1-x),(uint32_t)(y1-y)};
    }
    return (struct gfx_rect){r.x-12,r.y-12,r.width+24,r.height+28};
}
static void unpin(struct compositor *c,struct comp_node *n) { if (n->pinned.token) (void)c->surfaces.release(c->context,&n->pinned); }
static void dispose(struct compositor *c,struct comp_node *n) { damage(c,bounds(n));unpin(c,n);if (n->ref.token) (void)c->surfaces.drop(c->context,&n->ref);*n=(struct comp_node){0}; }
static bool config_valid(struct comp_config a) { return a.duration_ms<=5000 && a.curve>=ANIM_LINEAR && a.curve<=ANIM_SMOOTH && a.effect>=COMP_INSTANT && a.effect<=COMP_GENIE; }
bool comp_init(struct compositor *c,uint32_t width,uint32_t height,void *scratch,size_t bytes,struct comp_surfaces ops,void *context,struct comp_config config) {
    if (!c || !width || !height || width>1920 || height>1080 || !scratch || bytes<(size_t)width*height*4 || (uintptr_t)scratch>UINTPTR_MAX-bytes || !ops.hold || !ops.drop || !ops.acquire || !ops.release || !config_valid(config)) return false;
    *c=(struct compositor){.width=width,.height=height,.scratch={scratch,bytes,width,height,width*4,GFX_ARGB8888},.surfaces=ops,.context=context,.config=config,.effective=config.effect};
    damage(c,(struct gfx_rect){0,0,width,height});return true;
}
static void resolve(struct compositor *c,struct comp_node *n) {
    anim_finish(&n->animation);n->pose=n->animation.to;n->collapse=n->collapse_to;unpin(c,n);
    if (n->closing) dispose(c,n);else n->hidden=n->window.state==WM_MINIMIZED;
}
static void transition(struct compositor *c,struct comp_node *n,enum anim_kind kind,uint64_t now,uint32_t target_collapse) {
    if (n->animation.active) { n->pose=anim_sample(&n->animation,now);++c->stats.cancellations; }
    n->hidden=false;n->collapse_from=n->collapse;n->collapse_to=target_collapse;
    struct anim_pose target={target_collapse ? n->dock:n->window.rect,target_collapse ? 0:255};
    unsigned int ms=c->config.animations && c->effective!=COMP_INSTANT ? c->config.duration_ms:0;
    n->simple=c->effective!=COMP_GENIE || kind==ANIM_GEOMETRY;
    (void)anim_start(&n->animation,kind,n->pose,target,now,ms,c->config.curve);++c->stats.starts;
    if (ms && n->ref.token && !n->pinned.token) (void)c->surfaces.acquire(c->context,&n->ref,&n->pinned);
    if (!ms) resolve(c,n);
}
bool comp_tick(struct compositor *c,uint64_t now) {
    if (!c) return false;
    now=clock_now(c,now);unsigned int active=0;
    for (unsigned int i=0;i<COMP_NODES;++i) {
        struct comp_node *n=&c->nodes[i];if (!n->used || !n->animation.active) continue;
        struct gfx_rect old=bounds(n);n->pose=anim_sample(&n->animation,now);
        uint32_t p=anim_ease(n->animation.progress,n->animation.curve);
        n->collapse=(uint32_t)((int64_t)n->collapse_from+((int64_t)n->collapse_to-n->collapse_from)*p/65536);
        damage(c,old);damage(c,bounds(n));
        if (!n->animation.active) { ++c->stats.completions;resolve(c,n); } else ++active;
    }
    c->stats.active=active;if (active>c->stats.peak) c->stats.peak=active;return c->damage_count!=0;
}
bool comp_configure(struct compositor *c,struct comp_config config,uint64_t now) {
    if (!c || !config_valid(config)) return false;
    (void)comp_tick(c,now);c->config=config;c->effective=config.effect;c->slow=0;
    if (!config.animations || config.effect==COMP_INSTANT || !config.duration_ms) for (unsigned int i=0;i<COMP_NODES;++i) if (c->nodes[i].used && c->nodes[i].animation.active) { damage(c,bounds(&c->nodes[i]));resolve(c,&c->nodes[i]); }
    return true;
}
bool comp_dock(struct compositor *c,uint64_t id,struct gfx_rect r,uint64_t now) {
    struct comp_node *n=c ? node(c,id):NULL;
    if (!n || !r.width || !r.height || r.width>256 || r.height>256 || r.x<0 || r.y<0 || (uint64_t)r.x+r.width>c->width || (uint64_t)r.y+r.height>c->height) return false;
    if (!memcmp(&n->dock,&r,sizeof r)) return true;
    (void)comp_tick(c,now);damage(c,bounds(n));n->dock=r;
    if (n->animation.active && n->collapse_to) { transition(c,n,n->animation.kind,c->last_time,n->collapse_to);n->simple=true; }
    damage(c,bounds(n));return true;
}
bool comp_sync(struct compositor *c,const struct window_manager *m,uint64_t now) {
    if (!c || !m || m->count>WM_MAX) return false;
    (void)comp_tick(c,now);now=c->last_time;
    for (unsigned int i=0;i<COMP_NODES;++i) {
        struct comp_node *n=&c->nodes[i];if (n->used && !wm_find(m,n->window.id) && !n->closing) { damage(c,bounds(n));n->closing=true;transition(c,n,ANIM_CLOSE,now,65536); }
    }
    bool reordered=c->focus!=m->focus;c->focus=m->focus;unsigned int order[COMP_NODES],count=0;
    for (unsigned int z=0;z<m->count;++z) {
        const struct wm_window *w=&m->windows[m->z[z]];
        if (!w->id || !w->rect.width || !w->rect.height || w->rect.width>c->width || w->rect.height>c->height || w->rect.x< -8192 || w->rect.x>8192 || w->rect.y< -8192 || w->rect.y>8192) return false;
        struct comp_node *n=node(c,w->id);
        if (!n) {
            for (unsigned int i=0;i<COMP_NODES;++i) if (!c->nodes[i].used) { n=&c->nodes[i];break; }
            if (!n) { for (unsigned int i=0;i<COMP_NODES;++i) if (c->nodes[i].closing) { dispose(c,&c->nodes[i]);n=&c->nodes[i];break; } }
            if (!n) return false;
            unsigned int index=(unsigned int)(n-c->nodes);
            struct gfx_rect dock={(int32_t)(8+(index%16)*36),(int32_t)c->height-32,24,24};
            if ((uint64_t)dock.x+24>c->width) dock.x=(int32_t)c->width-24;
            *n=(struct comp_node){.used=true,.window=*w,.dock=dock,.full=w->rect,.pose={dock,0},.collapse=65536,.hidden=w->state==WM_MINIMIZED};
            if (!n->hidden) transition(c,n,ANIM_OPEN,now,0);
            reordered=true;
        } else {
            bool geometry=memcmp(&n->window.rect,&w->rect,sizeof w->rect)!=0;
            bool changed=memcmp(&n->window,w,sizeof *w)!=0;if (changed) damage(c,bounds(n));
            enum wm_state old=n->window.state;n->window=*w;
            if (old!=WM_MINIMIZED && w->state==WM_MINIMIZED) transition(c,n,ANIM_MINIMIZE,now,65536);
            else if (old==WM_MINIMIZED && w->state!=WM_MINIMIZED) { n->full=w->rect;transition(c,n,ANIM_RESTORE,now,0); }
            else if (geometry && w->state!=WM_MINIMIZED) {
                n->full=w->rect;n->collapse=0;
                if (m->capture==w->id) { unpin(c,n);anim_finish(&n->animation);n->pose=(struct anim_pose){w->rect,255};n->hidden=false; }
                else transition(c,n,ANIM_GEOMETRY,now,0);
            }
            if (changed) damage(c,bounds(n));
        }
        order[count++]=(unsigned int)(n-c->nodes);
    }
    for (unsigned int i=0;i<COMP_NODES;++i) if (c->nodes[i].used && c->nodes[i].closing) order[count++]=i;
    if (count!=c->count || memcmp(order,c->order,count*sizeof *order)) reordered=true;
    c->count=count;memcpy(c->order,order,count*sizeof *order);
    if (reordered) for (unsigned int i=0;i<COMP_NODES;++i) if (c->nodes[i].used && !c->nodes[i].hidden) damage(c,bounds(&c->nodes[i]));
    (void)comp_tick(c,now);return true;
}
bool comp_bind(struct compositor *c,uint64_t id,uint64_t surface,uint64_t now) {
    struct comp_node *n=c ? node(c,id):NULL;if (!n || n->closing) return false;
    (void)comp_tick(c,now);
    if (n->ref.object!=surface) {
        struct surface_ref ref={0};if (!c->surfaces.hold(c->context,surface,id,n->window.pid,&ref)) return false;
        unpin(c,n);if (n->ref.token) (void)c->surfaces.drop(c->context,&n->ref);n->ref=ref;
    }
    if (n->animation.active && !n->pinned.token) (void)c->surfaces.acquire(c->context,&n->ref,&n->pinned);
    damage(c,bounds(n));return true;
}
void comp_unbind(struct compositor *c,uint64_t id) { struct comp_node *n=c ? node(c,id):NULL;if (n) { unpin(c,n);if (n->ref.token) (void)c->surfaces.drop(c->context,&n->ref);n->content_generation=0;damage(c,bounds(n)); } }
void comp_cancel(struct compositor *c,uint64_t id) { struct comp_node *n=c ? node(c,id):NULL;if (n && n->animation.active) { ++c->stats.cancellations;damage(c,bounds(n));resolve(c,n); } }
void comp_destroy(struct compositor *c) { if (c) { for (unsigned int i=0;i<COMP_NODES;++i) if (c->nodes[i].used) dispose(c,&c->nodes[i]);c->count=0;c->stats.active=0; } }
void comp_feedback(struct compositor *c,uint64_t ns) {
    if (!c) return;
    c->stats.render_ns=ns;if (ns>c->stats.render_max_ns) c->stats.render_max_ns=ns;
    if (!c->config.adaptive || !c->config.animations) return;
    c->slow=ns>33333333 ? c->slow+1:0;
    if (c->slow>=3 && c->effective>COMP_INSTANT) {
        --c->effective;c->slow=0;++c->stats.quality_reductions;
        for (unsigned int i=0;i<COMP_NODES;++i) if (c->nodes[i].used && c->nodes[i].animation.active) {
            c->nodes[i].simple=true;if (c->effective==COMP_INSTANT) comp_cancel(c,c->nodes[i].window.id);
        }
    }
}
void comp_damage(struct compositor *c,struct gfx_rect r) { if (c) damage(c,r); }
void comp_background(struct compositor *c,bool (*paint)(void *,struct gfx_context *),void *ctx) { if(c) { c->background=paint;c->background_context=ctx;damage(c,(struct gfx_rect){0,0,c->width,c->height}); } }
static uint32_t read_argb(const uint8_t *p) { return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24; }
static void blend(struct gfx_surface *s,int x,int y,uint32_t color,uint32_t opacity) {
    uint8_t *p=s->pixels+(size_t)y*s->pitch+(size_t)x*4;unsigned int a=(color>>24)*opacity/255;if (!a) return;
    bool bgr=s->format==GFX_XBGR8888 || s->format==GFX_ABGR8888,alpha=s->format==GFX_ARGB8888 || s->format==GFX_ABGR8888;
    unsigned int da=alpha ? p[3]:255,out=a+(da*(255-a)+127)/255;
    for (unsigned int channel=0;channel<3;++channel) {
        unsigned int shift=(bgr ? 2-channel:channel)*8,src=(color>>shift)&255;
        unsigned int premul=src*a+(p[channel]*da*(255-a)+127)/255;p[channel]=(uint8_t)((premul+out/2)/out);
    }
    p[3]=alpha ? (uint8_t)out:0;
}
static bool layer(struct compositor *c,struct comp_node *n,const struct surface_view *view,struct gfx_surface *out) {
    uint32_t w=n->window.rect.width,h=n->window.rect.height;if ((size_t)w*h*4>c->scratch.bytes) return false;
    *out=(struct gfx_surface){c->scratch.pixels,c->scratch.bytes,w,h,w*4,GFX_ARGB8888};struct gfx_context canvas;if (!gfx_context_init(&canvas,out) || !gfx_clear(&canvas,0)) return false;
    struct window_manager m={0};m.count=1;m.windows[0]=n->window;m.windows[0].rect=(struct gfx_rect){0,0,w,h};m.windows[0].state=WM_NORMAL;m.focus=c->focus==n->window.id ? n->window.id:0;
    if (!wm_paint(&m,&canvas)) return false;
    if (view && view->token) {
        struct gfx_rect content=wm_content(&m.windows[0]);
        struct gfx_surface target={out->pixels+(size_t)content.y*out->pitch+4,out->bytes-(size_t)content.y*out->pitch-4,content.width,content.height,out->pitch,GFX_ARGB8888};
        struct gfx_context target_context;if (!gfx_context_init(&target_context,&target) || !gfx_resize(&target_context,&view->surface)) return false;
        for (uint32_t y=h-WM_RADIUS;y<h;++y) for (uint32_t x=0;x<w;++x) {
            uint32_t xx=x<w/2 ? x:w-1-x,yy=h-1-y;if (xx<WM_RADIUS) { int dx=WM_RADIUS-1-(int)xx,dy=WM_RADIUS-1-(int)yy;if (dx*dx+dy*dy>WM_RADIUS*WM_RADIUS) memset(out->pixels+(size_t)y*out->pitch+x*4,0,4); }
        }
    }
    return true;
}
static bool intersects(struct gfx_rect a,struct gfx_rect b) { return (int64_t)a.x<b.x+(int64_t)b.width && (int64_t)b.x<a.x+(int64_t)a.width && (int64_t)a.y<b.y+(int64_t)b.height && (int64_t)b.y<a.y+(int64_t)a.height; }
static void affine(struct gfx_context *canvas,const struct gfx_surface *src,struct anim_pose pose) {
    int64_t x0=pose.rect.x>canvas->clip.x ? pose.rect.x:canvas->clip.x,y0=pose.rect.y>canvas->clip.y ? pose.rect.y:canvas->clip.y;
    int64_t x1=(int64_t)pose.rect.x+pose.rect.width<(int64_t)canvas->clip.x+canvas->clip.width ? (int64_t)pose.rect.x+pose.rect.width:(int64_t)canvas->clip.x+canvas->clip.width;
    int64_t y1=(int64_t)pose.rect.y+pose.rect.height<(int64_t)canvas->clip.y+canvas->clip.height ? (int64_t)pose.rect.y+pose.rect.height:(int64_t)canvas->clip.y+canvas->clip.height;
    for (int64_t y=y0;y<y1;++y) for (int64_t x=x0;x<x1;++x) {
        size_t sx=(size_t)((x-pose.rect.x)*src->width/pose.rect.width),sy=(size_t)((y-pose.rect.y)*src->height/pose.rect.height);
        blend(&canvas->surface,(int)x,(int)y,read_argb(src->pixels+sy*src->pitch+sx*4),pose.opacity);
    }
}
static bool genie(struct gfx_context *canvas,const struct gfx_surface *src,struct comp_node *n) {
    struct gfx_rect r=n->full,d=n->dock;bool horizontal=d.y+(int32_t)d.height>r.y && d.y<r.y+(int32_t)r.height;
    int64_t test,cross,span;if (!anim_mesh(&r,&d,n->collapse,0,horizontal,&test,&cross,&span)) return false;
    int start=horizontal ? canvas->clip.x:canvas->clip.y,end=start+(int)(horizontal ? canvas->clip.width:canvas->clip.height);
    for (int primary=start;primary<end;++primary) {
        int64_t wanted=(int64_t)primary*65536+32768,first,last;
        (void)anim_mesh(&r,&d,n->collapse,0,horizontal,&first,&cross,&span);(void)anim_mesh(&r,&d,n->collapse,65536,horizontal,&last,&cross,&span);
        if (wanted<first || wanted>=last) continue;
        uint32_t lo=0,hi=65536;
        for (unsigned int i=0;i<16;++i) { uint32_t mid=(lo+hi)/2;(void)anim_mesh(&r,&d,n->collapse,mid,horizontal,&test,&cross,&span);if (test<=wanted) lo=mid;else hi=mid; }
        (void)anim_mesh(&r,&d,n->collapse,lo,horizontal,&test,&cross,&span);if (span<=0) continue;
        int a=(int)(cross/65536),b=(int)((cross+span+65535)/65536),clip0=horizontal ? canvas->clip.y:canvas->clip.x,clip1=clip0+(int)(horizontal ? canvas->clip.height:canvas->clip.width);
        if (a<clip0) a=clip0;
        if (b>clip1) b=clip1;
        for (int secondary=a;secondary<b;++secondary) {
            int64_t offset=(int64_t)secondary*65536+32768-cross;if (offset<0 || offset>=span) continue;
            size_t u=(size_t)(offset*(int64_t)(horizontal ? src->height:src->width)/span),v=(size_t)((uint64_t)lo*(horizontal ? src->width:src->height)/65536);
            size_t sx=horizontal ? v:u,sy=horizontal ? u:v;if (sx>=src->width || sy>=src->height) continue;
            blend(&canvas->surface,horizontal ? primary:secondary,horizontal ? secondary:primary,read_argb(src->pixels+sy*src->pitch+sx*4),n->pose.opacity);
        }
    }
    return true;
}
bool comp_render(struct compositor *c,struct gfx_frame *frame,void (*overlay)(void *,struct gfx_context *),void *overlay_context) {
    if (!c || !frame || frame->canvas.surface.width!=c->width || frame->canvas.surface.height!=c->height) return false;
    uintptr_t a=(uintptr_t)c->scratch.pixels,b=(uintptr_t)frame->canvas.surface.pixels;
    if (a<b+frame->canvas.surface.bytes && b<a+c->scratch.bytes) return false;
    struct surface_view views[COMP_NODES]={0};bool transient[COMP_NODES]={0},ok=true;
    for (unsigned int i=0;i<COMP_NODES;++i) if (c->nodes[i].used && !c->nodes[i].hidden) {
        if (c->nodes[i].pinned.token) views[i]=c->nodes[i].pinned;
        else if (c->nodes[i].ref.token) transient[i]=c->surfaces.acquire(c->context,&c->nodes[i].ref,&views[i]);
        if (views[i].token) c->nodes[i].content_generation=views[i].generation;
    }
    unsigned int count=c->damage_count;
    for (unsigned int d=0;d<count && ok;++d) {
        struct gfx_rect dirty=c->damage[d];if (!gfx_frame_region(frame,dirty)) { ok=false;break; }
        c->stats.damage_pixels+=(uint64_t)dirty.width*dirty.height;
        struct gfx_context *canvas=&frame->canvas;
        if(c->background) { if(!c->background(c->background_context,canvas)) { ok=false;break; } }
        else (void)gfx_gradient(canvas,(struct gfx_rect){0,0,c->width,c->height},0xff111820,0xff292d34,true);
        for (unsigned int z=0;z<c->count && ok;++z) {
            unsigned int index=c->order[z];struct comp_node *n=&c->nodes[index];if (!n->used || n->hidden || !intersects(bounds(n),dirty)) continue;
            bool covered=false;
            for (unsigned int next=z+1;next<c->count;++next) {
                unsigned int j=c->order[next];struct comp_node *top=&c->nodes[j];
                if (!top->used || top->hidden || top->animation.active || !views[j].opaque || top->pose.opacity!=255) continue;
                struct gfx_rect a=bounds(n),b=top->pose.rect;
                if (a.x>=b.x+WM_RADIUS && a.y>=b.y+WM_RADIUS && (int64_t)a.x+a.width<=(int64_t)b.x+b.width-WM_RADIUS && (int64_t)a.y+a.height<=(int64_t)b.y+b.height-WM_RADIUS) { covered=true;break; }
            }
            if (covered) { ++c->stats.occluded;continue; }
            if (!n->animation.active && frame->profile.shadow_blur) {
                unsigned int blur=frame->profile.shadow_blur>8 ? 8:frame->profile.shadow_blur;
                size_t needed=gfx_shadow_scratch(canvas,n->pose.rect,WM_RADIUS,blur,0,3);
                if (needed && needed<=c->scratch.bytes) (void)gfx_shadow(canvas,n->pose.rect,WM_RADIUS,blur,0,3,0x60000000,c->scratch.pixels,c->scratch.bytes);
            }
            struct gfx_surface source;if (!layer(c,n,&views[index],&source)) { ok=false;break; }
            bool warped=n->animation.active && !n->simple && n->animation.kind!=ANIM_GEOMETRY;
            if (!warped || !genie(canvas,&source,n)) affine(canvas,&source,n->pose);
        }
        if (overlay) overlay(overlay_context,canvas);
    }
    for (unsigned int i=0;i<COMP_NODES;++i) if (transient[i]) (void)c->surfaces.release(c->context,&views[i]);
    if (ok) { c->damage_count=0;if (count) ++c->stats.frames; }
    return ok;
}
