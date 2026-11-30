#include <graphics_present.h>
#include <runtime.h>

static bool lock(struct gfx_presenter *p) {
    uint32_t expected=0;
    return p && hal_atomic_u32_compare_exchange(&p->held,&expected,1);
}
static void unlock(struct gfx_presenter *p) { hal_atomic_u32_store(&p->held,0); }
static uint64_t add(uint64_t a,uint64_t b) { return a>UINT64_MAX-b ? UINT64_MAX:a+b; }
static bool permitted(struct gfx_present_state *s) { return s->ready && s->ops.current_id(s->context); }
static unsigned int fps(const struct gfx_present_state *s) {
    unsigned int cap=s->config.quality==GFX_QUALITY_HIGH ? 60:s->config.quality==GFX_QUALITY_MEDIUM ? 20:10;
    return s->config.max_fps<cap ? s->config.max_fps:cap;
}
static uint64_t period(const struct gfx_present_state *s) { return (1000000000ull+fps(s)-1)/fps(s); }
static void notify(struct gfx_present_ops ops,void *context) { if (ops.notify) ops.notify(context); }
static void copy_rect(const struct gfx_surface *to,const struct gfx_surface *from,struct gfx_rect r) {
    for (size_t y=0;y<r.height;++y)
        memcpy(to->pixels+((size_t)r.y+y)*to->pitch+(size_t)r.x*4,
               from->pixels+((size_t)r.y+y)*from->pitch+(size_t)r.x*4,(size_t)r.width*4);
}
static struct gfx_rect full(const struct gfx_present_state *s) { return (struct gfx_rect){0,0,(uint32_t)s->output.width,(uint32_t)s->output.height}; }
static int64_t min64(int64_t a,int64_t b) { return a<b ? a:b; }
static int64_t max64(int64_t a,int64_t b) { return a>b ? a:b; }
static struct gfx_rect clipped(struct gfx_present_state *s,struct gfx_rect r) {
    int64_t x0=max64(0,r.x),y0=max64(0,r.y),x1=min64(s->output.width,(int64_t)r.x+r.width),y1=min64(s->output.height,(int64_t)r.y+r.height);
    return x0>=x1 || y0>=y1 ? (struct gfx_rect){0,0,0,0}:(struct gfx_rect){(int32_t)x0,(int32_t)y0,(uint32_t)(x1-x0),(uint32_t)(y1-y0)};
}
static bool touches(struct gfx_rect a,struct gfx_rect b) {
    return a.x<=(int64_t)b.x+b.width && b.x<=(int64_t)a.x+a.width && a.y<=(int64_t)b.y+b.height && b.y<=(int64_t)a.y+a.height;
}
static struct gfx_rect united(struct gfx_rect a,struct gfx_rect b) {
    int64_t x=min64(a.x,b.x),y=min64(a.y,b.y);
    return (struct gfx_rect){(int32_t)x,(int32_t)y,(uint32_t)(max64((int64_t)a.x+a.width,(int64_t)b.x+b.width)-x),(uint32_t)(max64((int64_t)a.y+a.height,(int64_t)b.y+b.height)-y)};
}
static void damage(struct gfx_present_state *s,struct gfx_rect r) {
    if (!r.width || !r.height) return;
    for (unsigned int i=0;i<s->dirty_count;) {
        if (touches(r,s->dirty[i])) {
            r=united(r,s->dirty[i]);s->dirty[i]=s->dirty[--s->dirty_count];s->stats.merges=add(s->stats.merges,1);i=0;
        } else ++i;
    }
    if (s->dirty_count==GFX_DAMAGE_MAX) { s->dirty_count=1;s->dirty[0]=full(s);s->stats.merges=add(s->stats.merges,1); }
    else s->dirty[s->dirty_count++]=r;
}
static bool valid_config(unsigned int rate,enum gfx_quality quality) { return rate && rate<=GFX_PRESENT_MAX_FPS && quality>=GFX_QUALITY_HIGH && quality<=GFX_QUALITY_LOW; }
enum gfx_present_result gfx_present_init(struct gfx_presenter *p,const struct gfx_surface *output,struct gfx_present_config config,const struct gfx_present_ops *ops,void *context) {
    if (!p || !gfx_surface_valid(output) || output->width>1920 || output->height>1080 || !valid_config(config.max_fps,config.quality) ||
        !ops || !ops->allocate || !ops->release || !ops->now_ns || !ops->current_id || !ops->current_id(context)) return GFX_PRESENT_INVALID;
    size_t bytes=output->width*output->height*4;
    if (bytes>GFX_PRESENT_MAX_BYTES/2 || bytes>config.byte_budget/2) return GFX_PRESENT_MEMORY;
    if (!lock(p)) return GFX_PRESENT_BUSY;
    if (p->state.ready || p->state.generation==UINT64_MAX) { unlock(p);return GFX_PRESENT_INVALID; }
    void *a=ops->allocate(context,bytes);
    if (!a) { unlock(p);return GFX_PRESENT_MEMORY; }
    void *b=ops->allocate(context,bytes);
    if (!b) { ops->release(context,a,bytes);unlock(p);return GFX_PRESENT_MEMORY; }
    uint64_t generation=add(p->state.generation,1);
    p->state=(struct gfx_present_state){.output=*output,.ops=*ops,.context=context,.config=config,.ready=true,.generation=generation};
    struct gfx_present_state *s=&p->state;
    (void)gfx_cursor_init(&s->cursor,(uint32_t)output->width,(uint32_t)output->height);s->displayed_cursor=s->cursor;
    s->buffers[0]=(struct gfx_surface){a,bytes,output->width,output->height,output->width*4,output->format};
    s->buffers[1]=s->buffers[0];s->buffers[1].pixels=b;s->stats.buffer_bytes=2*bytes;
    copy_rect(&s->buffers[0],output,full(s));copy_rect(&s->buffers[1],output,full(s));
    unlock(p);return GFX_PRESENT_OK;
}
enum gfx_present_result gfx_present_destroy(struct gfx_presenter *p) {
    if (!p) return GFX_PRESENT_INVALID;
    if (!lock(p)) return GFX_PRESENT_BUSY;
    struct gfx_present_state *s=&p->state;
    if (!permitted(s)) { unlock(p);return GFX_PRESENT_INVALID; }
    struct gfx_present_ops ops=s->ops;void *context=s->context;
    struct gfx_rect old=clipped(s,gfx_cursor_bounds(&s->displayed_cursor));
    if (old.width && old.height) copy_rect(&s->output,&s->buffers[s->front],old);
    ops.release(context,s->buffers[0].pixels,s->buffers[0].bytes);ops.release(context,s->buffers[1].pixels,s->buffers[1].bytes);
    uint64_t generation=s->generation;
    *s=(struct gfx_present_state){.generation=generation};unlock(p);notify(ops,context);return GFX_PRESENT_OK;
}
enum gfx_present_result gfx_frame_begin(struct gfx_presenter *p,struct gfx_frame *f) {
    if (!p || !f) return GFX_PRESENT_INVALID;
    if (!lock(p)) return GFX_PRESENT_BUSY;
    struct gfx_present_state *s=&p->state;
    if (!permitted(s) || s->generation==UINT64_MAX) { unlock(p);return GFX_PRESENT_INVALID; }
    s->generation++;s->lease=s->ops.current_id(s->context);s->active=true;s->render_start=s->ops.now_ns(s->context);
    *f=(struct gfx_frame){.presenter=p,.generation=s->generation,.owner=s->lease,.identity=s->ops.current_id,.identity_context=s->context,
        .profile={s->config.quality==GFX_QUALITY_HIGH,s->config.quality!=GFX_QUALITY_LOW,s->config.quality==GFX_QUALITY_HIGH ? 16u:s->config.quality==GFX_QUALITY_MEDIUM ? 4u:0u,fps(s)}};
    (void)gfx_context_init(&f->canvas,&s->buffers[1-s->front]);
    (void)gfx_set_clip(&f->canvas,(struct gfx_rect){0,0,0,0});return GFX_PRESENT_OK;
}
static bool frame_valid(struct gfx_frame *f) {
    if (!f || !f->presenter || !f->identity || f->identity(f->identity_context)!=f->owner) return false;
    struct gfx_presenter *p=f->presenter;struct gfx_present_state *s=&p->state;
    return hal_atomic_u32_load(&p->held) && s->ready && s->active && s->generation==f->generation && s->lease==f->owner && s->ops.current_id(s->context)==f->owner;
}
bool gfx_frame_region(struct gfx_frame *f,struct gfx_rect r) {
    if (!frame_valid(f) || r.width>GFX_MAX_DIMENSION || r.height>GFX_MAX_DIMENSION) return false;
    struct gfx_present_state *s=&f->presenter->state;
    r=clipped(s,r);damage(s,r);return gfx_set_clip(&f->canvas,r);
}
static enum gfx_present_result finish(struct gfx_frame *f,bool abort) {
    if (!frame_valid(f)) return GFX_PRESENT_INVALID;
    struct gfx_presenter *p=f->presenter;struct gfx_present_state *s=&p->state;
    uint64_t now=s->ops.now_ns(s->context),elapsed=now>=s->render_start ? now-s->render_start:0;
    if (now<s->render_start) s->stats.clock_anomalies=add(s->stats.clock_anomalies,1);
    if (abort) {
        for (unsigned int i=0;i<s->dirty_count;++i) copy_rect(&s->buffers[1-s->front],&s->buffers[s->front],s->dirty[i]);
        s->dirty_count=0;s->pending_render=0;
    } else {
        s->stats.commits=add(s->stats.commits,1);s->stats.render_ns=elapsed;
        s->stats.render_max_ns=s->stats.render_max_ns>elapsed ? s->stats.render_max_ns:elapsed;
        s->pending_render=s->dirty_count ? add(s->pending_render,elapsed):0;
    }
    struct gfx_present_ops ops=s->ops;void *context=s->context;
    s->active=false;s->lease=0;f->presenter=NULL;unlock(p);notify(ops,context);return GFX_PRESENT_OK;
}
enum gfx_present_result gfx_frame_end(struct gfx_frame *f) { return finish(f,false); }
enum gfx_present_result gfx_frame_abort(struct gfx_frame *f) { return finish(f,true); }
static enum gfx_present_result due(struct gfx_present_state *s,uint64_t now,uint64_t *wait) {
    *wait=0;
    if (s->cursor.visible && s->cursor.shape==GFX_CURSOR_WAIT) {
        s->cursor.phase=(uint8_t)((now/GFX_CURSOR_WAIT_NS)%8);
        s->cursor_pending=!gfx_cursor_same_visual(&s->cursor,&s->displayed_cursor);
    }
    if (!s->dirty_count && !s->cursor_pending) {
        if (s->cursor.visible && s->cursor.shape==GFX_CURSOR_WAIT) { *wait=GFX_CURSOR_WAIT_NS-now%GFX_CURSOR_WAIT_NS;return GFX_PRESENT_DEFERRED; }
        return GFX_PRESENT_IDLE;
    }
    uint64_t interval=period(s);
    if (now>UINT64_MAX-interval || (s->presented && now<s->last_present)) return GFX_PRESENT_CLOCK;
    if (s->presented && now-s->last_present<interval) { *wait=interval-(now-s->last_present);return GFX_PRESENT_DEFERRED; }
    return GFX_PRESENT_OK;
}
enum gfx_present_result gfx_present_query(struct gfx_presenter *p,uint64_t *wait) {
    if (!p || !wait) return GFX_PRESENT_INVALID;
    *wait=0;if (!lock(p)) return GFX_PRESENT_BUSY;
    struct gfx_present_state *s=&p->state;
    enum gfx_present_result r=permitted(s) ? due(s,s->ops.now_ns(s->context),wait):GFX_PRESENT_INVALID;
    unlock(p);return r;
}
enum gfx_present_result gfx_present(struct gfx_presenter *p,uint64_t *wait) {
    if (!p || !wait) return GFX_PRESENT_INVALID;
    *wait=0;if (!lock(p)) return GFX_PRESENT_BUSY;
    struct gfx_present_state *s=&p->state;
    if (!permitted(s)) { unlock(p);return GFX_PRESENT_INVALID; }
    uint64_t start=s->ops.now_ns(s->context);enum gfx_present_result r=due(s,start,wait);
    if (r!=GFX_PRESENT_OK) {
        if (r==GFX_PRESENT_IDLE) s->stats.idle_calls=add(s->stats.idle_calls,1);
        if (r==GFX_PRESENT_DEFERRED) s->stats.deferred_calls=add(s->stats.deferred_calls,1);
        unlock(p);return r;
    }
    unsigned int back=1-s->front;uint64_t pixels=0;
    for (unsigned int i=0;i<s->dirty_count;++i) {
        copy_rect(&s->output,&s->buffers[back],s->dirty[i]);
        copy_rect(&s->buffers[s->front],&s->buffers[back],s->dirty[i]);
        pixels+=(uint64_t)s->dirty[i].width*s->dirty[i].height;
    }
    struct gfx_rect old=clipped(s,gfx_cursor_bounds(&s->displayed_cursor)),next=clipped(s,gfx_cursor_bounds(&s->cursor));
    if (old.width && old.height) { copy_rect(&s->output,&s->buffers[back],old);pixels+=(uint64_t)old.width*old.height; }
    if (next.width && next.height) {
        if (next.x!=old.x || next.y!=old.y || next.width!=old.width || next.height!=old.height) {
            copy_rect(&s->output,&s->buffers[back],next);pixels+=(uint64_t)next.width*next.height;
        }
        struct gfx_context overlay;(void)gfx_context_init(&overlay,&s->output);(void)gfx_cursor_draw(&overlay,&s->cursor);
    }
    s->displayed_cursor=s->cursor;s->cursor_pending=false;
    s->front=back;s->dirty_count=0;s->presented=true;s->last_present=start;
    uint64_t end=s->ops.now_ns(s->context),elapsed=end>=start ? end-start:0;
    if (end<start) s->stats.clock_anomalies=add(s->stats.clock_anomalies,1);
    s->stats.present_ns=elapsed;s->stats.present_max_ns=s->stats.present_max_ns>elapsed ? s->stats.present_max_ns:elapsed;
    s->stats.frame_ns=add(s->pending_render,elapsed);s->pending_render=0;
    s->stats.frame_max_ns=s->stats.frame_max_ns>s->stats.frame_ns ? s->stats.frame_max_ns:s->stats.frame_ns;
    s->stats.frames=add(s->stats.frames,1);s->stats.copied_pixels=add(s->stats.copied_pixels,pixels);
    if (s->config.adaptive && s->stats.frame_ns>period(s)) {
        if (++s->slow_frames==3) { if (s->config.quality<GFX_QUALITY_LOW) s->config.quality++;s->slow_frames=0; }
    } else s->slow_frames=0;
    struct gfx_present_ops ops=s->ops;void *context=s->context;unlock(p);notify(ops,context);return GFX_PRESENT_OK;
}
enum gfx_present_result gfx_present_configure(struct gfx_presenter *p,unsigned int rate,enum gfx_quality quality,bool adaptive) {
    if (!p || !valid_config(rate,quality)) return GFX_PRESENT_INVALID;
    if (!lock(p)) return GFX_PRESENT_BUSY;
    struct gfx_present_state *s=&p->state;if (!permitted(s)) { unlock(p);return GFX_PRESENT_INVALID; }
    s->config.max_fps=rate;s->config.quality=quality;s->config.adaptive=adaptive;s->slow_frames=0;
    struct gfx_present_ops ops=s->ops;void *context=s->context;unlock(p);notify(ops,context);return GFX_PRESENT_OK;
}
enum gfx_present_result gfx_present_snapshot(struct gfx_presenter *p,struct gfx_present_stats *out) {
    if (!p || !out) return GFX_PRESENT_INVALID;
    if (!lock(p)) return GFX_PRESENT_BUSY;
    struct gfx_present_state *s=&p->state;if (!permitted(s)) { unlock(p);return GFX_PRESENT_INVALID; }
    *out=s->stats;out->dirty_count=s->dirty_count;out->quality=s->config.quality;out->effective_fps=fps(s);
    unlock(p);return GFX_PRESENT_OK;
}
enum gfx_present_result gfx_present_cursor_update(struct gfx_presenter *p,const struct gfx_cursor *cursor) {
    if (!p || !gfx_cursor_valid(cursor)) return GFX_PRESENT_INVALID;
    if (!lock(p)) return GFX_PRESENT_BUSY;
    struct gfx_present_state *s=&p->state;
    if (!permitted(s) || cursor->width!=s->output.width || cursor->height!=s->output.height) { unlock(p);return GFX_PRESENT_INVALID; }
    s->cursor=*cursor;s->cursor_pending=!gfx_cursor_same_visual(cursor,&s->displayed_cursor);
    struct gfx_present_ops ops=s->ops;void *context=s->context;unlock(p);notify(ops,context);return GFX_PRESENT_OK;
}
enum gfx_present_result gfx_present_cursor_snapshot(struct gfx_presenter *p,struct gfx_cursor *cursor) {
    if (!p || !cursor) return GFX_PRESENT_INVALID;
    if (!lock(p)) return GFX_PRESENT_BUSY;
    struct gfx_present_state *s=&p->state;if (!permitted(s)) { unlock(p);return GFX_PRESENT_INVALID; }
    *cursor=s->cursor;unlock(p);return GFX_PRESENT_OK;
}
