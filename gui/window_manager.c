#include <window_manager.h>
#include <runtime.h>
#include <utf8.h>
static struct wm_window *find(struct window_manager *m,uint64_t id) {
    for (unsigned int i=0;i<WM_MAX;++i) if (id && m->windows[i].id==id) return &m->windows[i];
    return NULL;
}
const struct wm_window *wm_find(const struct window_manager *m,uint64_t id) { return m ? find((struct window_manager *)m,id):NULL; }
static bool title_valid(const char *text,size_t bytes) {
    if ((!text && bytes) || bytes>WM_TITLE_MAX || (text && (uintptr_t)text>UINTPTR_MAX-bytes)) return false;
    for (size_t at=0;at<bytes;) { uint32_t scalar;size_t n=utf8_decode(text+at,bytes-at,&scalar);
        if (!n || (n==1 && scalar==0xfffd) || scalar<32 || scalar==127) return false;
        at+=n;
    }
    return true;
}
bool wm_init(struct window_manager *m,struct gfx_rect area) {
    if (!m || area.x<0 || area.y<0 || area.width<WM_MIN_WIDTH || area.height<WM_MIN_HEIGHT ||
            (uint64_t)area.x+area.width>1920 || (uint64_t)area.y+area.height>1080) return false;
    *m=(struct window_manager){.workarea=area};return true;
}
static struct gfx_rect bounded(const struct window_manager *m,struct gfx_rect r) {
    const struct gfx_rect *a=&m->workarea;
    if (r.width<WM_MIN_WIDTH) r.width=WM_MIN_WIDTH;
    if (r.height<WM_MIN_HEIGHT) r.height=WM_MIN_HEIGHT;
    if (r.width>a->width) r.width=a->width;
    if (r.height>a->height) r.height=a->height;
    if (r.x<a->x) r.x=a->x;
    if (r.y<a->y) r.y=a->y;
    if ((int64_t)r.x+r.width>(int64_t)a->x+a->width) r.x=(int32_t)((int64_t)a->x+a->width-r.width);
    if ((int64_t)r.y+r.height>(int64_t)a->y+a->height) r.y=(int32_t)((int64_t)a->y+a->height-r.height);
    return r;
}
static void front(struct window_manager *m,struct wm_window *w) {
    unsigned int slot=(unsigned int)(w-m->windows),at=0;
    while (at<m->count && m->z[at]!=slot) ++at;
    if (at==m->count) return;
    for (unsigned int i=at;i+1<m->count;++i) m->z[i]=m->z[i+1];
    m->z[m->count-1]=slot;m->focus=w->id;
}
static void refocus(struct window_manager *m) {
    m->focus=0;
    for (unsigned int i=m->count;i>0;--i) if (m->windows[m->z[i-1]].state!=WM_MINIMIZED) { m->focus=m->windows[m->z[i-1]].id;break; }
}
bool wm_create(struct window_manager *m,uint64_t id,uint64_t endpoint,uint64_t pid,struct gfx_rect r,enum gfx_icon icon,const char *title,size_t bytes) {
    if (!m || !m->workarea.width || !id || !endpoint || !pid || find(m,id) || m->count==WM_MAX || (unsigned int)icon>=GFX_ICON_COUNT || !title_valid(title,bytes)) return false;
    unsigned int owned=0,slot=WM_MAX;
    for (unsigned int i=0;i<WM_MAX;++i) { if (m->windows[i].pid==pid) ++owned;if (!m->windows[i].id && slot==WM_MAX) slot=i; }
    if (owned>=4 || slot==WM_MAX) return false;
    r=bounded(m,r);struct wm_window *w=&m->windows[slot];
    *w=(struct wm_window){.id=id,.endpoint=endpoint,.pid=pid,.rect=r,.normal=r,.icon=icon};
    if (bytes) memcpy(w->title,title,bytes);
    m->z[m->count++]=slot;m->focus=id;return true;
}
void wm_cancel_pointer(struct window_manager *m) { if (m) { m->capture=0;m->capture_part=WM_NONE;m->edges=0;m->left=false;m->resync=false; } }
bool wm_apply(struct window_manager *m,uint64_t actor,uint64_t id,enum wm_action action,int32_t a,int32_t b) {
    if (!m) return false;
    struct wm_window *w=find(m,id);if (!w || (actor && actor!=w->endpoint)) return false;
    if (action==WM_CLOSE) {
        unsigned int slot=(unsigned int)(w-m->windows),at=0;while (at<m->count && m->z[at]!=slot) ++at;
        if (at==m->count) return false;
        for (unsigned int i=at;i+1<m->count;++i) m->z[i]=m->z[i+1];
        m->z[--m->count]=0;*w=(struct wm_window){0};
        if (m->capture==id) { bool held=m->left;wm_cancel_pointer(m);m->resync=held; }
        if (m->focus==id) refocus(m);
        return true;
    }
    if (action==WM_MINIMIZE) {
        if (w->state!=WM_MINIMIZED) { w->resume=w->state;w->state=WM_MINIMIZED; }
        if (m->capture==id) { bool held=m->left;wm_cancel_pointer(m);m->resync=held; }
        if (m->focus==id) refocus(m);
        return true;
    }
    if (action==WM_MAXIMIZE) {
        if (w->state==WM_NORMAL) w->normal=w->rect;
        w->rect=m->workarea;w->state=WM_MAXIMIZED;front(m,w);return true;
    }
    if (action==WM_RESTORE) {
        if (w->state==WM_MINIMIZED && w->resume==WM_MAXIMIZED) { w->state=WM_MAXIMIZED;w->rect=m->workarea; }
        else { w->state=WM_NORMAL;w->rect=bounded(m,w->normal); }
        front(m,w);return true;
    }
    if (action==WM_FOCUS) { if (w->state==WM_MINIMIZED) return false;front(m,w);return true; }
    if (w->state!=WM_NORMAL) return false;
    struct gfx_rect r=w->rect;
    if (action==WM_MOVE) { r.x=a;r.y=b; }
    else if (action==WM_RESIZE) { if (a<=0 || b<=0) return false;r.width=(uint32_t)a;r.height=(uint32_t)b; }
    else return false;
    w->normal=w->rect=bounded(m,r);return true;
}
bool wm_set_title(struct window_manager *m,uint64_t actor,uint64_t id,const char *title,size_t bytes) {
    struct wm_window *w=m ? find(m,id):NULL;if (!w || (actor && actor!=w->endpoint) || !title_valid(title,bytes)) return false;
    memset(w->title,0,sizeof w->title);if (bytes) memcpy(w->title,title,bytes);return true;
}
bool wm_set_icon(struct window_manager *m,uint64_t actor,uint64_t id,enum gfx_icon icon) {
    struct wm_window *w=m ? find(m,id):NULL;if (!w || (actor && actor!=w->endpoint) || (unsigned int)icon>=GFX_ICON_COUNT) return false;
    w->icon=icon;return true;
}
void wm_reap(struct window_manager *m,uint64_t endpoint) {
    if (!m || !endpoint) return;
    for (unsigned int i=0;i<WM_MAX;++i) if (m->windows[i].endpoint==endpoint) (void)wm_apply(m,0,m->windows[i].id,WM_CLOSE,0,0);
}
static bool inside(struct gfx_rect r,int32_t x,int32_t y) { return x>=r.x && y>=r.y && (int64_t)x<(int64_t)r.x+r.width && (int64_t)y<(int64_t)r.y+r.height; }
struct wm_hit wm_hit_test(const struct window_manager *m,int32_t x,int32_t y) {
    if (!m) return (struct wm_hit){0};
    for (unsigned int z=m->count;z>0;--z) {
        const struct wm_window *w=&m->windows[m->z[z-1]];struct gfx_rect r=w->rect;
        if (w->state==WM_MINIMIZED || !inside(r,x,y)) continue;
        int32_t px=x-r.x,py=y-r.y,xx=px<(int32_t)r.width/2 ? px:(int32_t)r.width-1-px,yy=py<(int32_t)r.height/2 ? py:(int32_t)r.height-1-py;
        if (xx<WM_RADIUS && yy<WM_RADIUS) { int dx=WM_RADIUS-1-xx,dy=WM_RADIUS-1-yy;if (dx*dx+dy*dy>WM_RADIUS*WM_RADIUS) continue; }
        unsigned int edges=0;
        if (w->state==WM_NORMAL) { if (px<5) edges|=WM_LEFT;if (px>=(int32_t)r.width-5) edges|=WM_RIGHT;if (py<5) edges|=WM_TOP;if (py>=(int32_t)r.height-5) edges|=WM_BOTTOM; }
        if (edges) return (struct wm_hit){w->id,WM_EDGE,edges};
        if (py<WM_TITLE_HEIGHT) {
            if (py>=6 && py<22) { if (px>=10 && px<26) return (struct wm_hit){w->id,WM_BUTTON_CLOSE,0};if (px>=32 && px<48) return (struct wm_hit){w->id,WM_BUTTON_MINIMIZE,0};if (px>=54 && px<70) return (struct wm_hit){w->id,WM_BUTTON_MAXIMIZE,0}; }
            return (struct wm_hit){w->id,WM_TITLE,0};
        }
        return (struct wm_hit){w->id,WM_CONTENT,0};
    }
    return (struct wm_hit){0};
}
static int32_t clamp64(int64_t n,int32_t low,int32_t high) { return n<low ? low:n>high ? high:(int32_t)n; }
bool wm_pointer(struct window_manager *m,int32_t x,int32_t y,uint8_t buttons) {
    if (!m || (buttons&~7u)) return false;
    if (m->resync) { m->left=!!(buttons&1);if (!m->left) m->resync=false;return true; }
    bool down=buttons&1,pressed=down && !m->left,released=!down && m->left;m->left=down;
    if (m->capture) {
        struct wm_window *w=find(m,m->capture);
        if (!w || w->state==WM_MINIMIZED) { wm_cancel_pointer(m);return true; }
        if (w->state==WM_NORMAL && (m->capture_part==WM_TITLE || m->capture_part==WM_EDGE)) {
            int64_t dx=(int64_t)x-m->anchor_x,dy=(int64_t)y-m->anchor_y;struct gfx_rect r=m->drag_start,a=m->workarea;
            if (m->capture_part==WM_TITLE) {
                r.x=clamp64((int64_t)r.x+dx,a.x,(int32_t)(a.x+a.width-r.width));r.y=clamp64((int64_t)r.y+dy,a.y,(int32_t)(a.y+a.height-r.height));
            } else {
                int32_t right=r.x+(int32_t)r.width,bottom=r.y+(int32_t)r.height;
                if (m->edges&WM_LEFT) r.x=clamp64((int64_t)r.x+dx,a.x,right-WM_MIN_WIDTH);
                if (m->edges&WM_TOP) r.y=clamp64((int64_t)r.y+dy,a.y,bottom-WM_MIN_HEIGHT);
                if (m->edges&WM_RIGHT) right=clamp64((int64_t)right+dx,r.x+WM_MIN_WIDTH,(int32_t)(a.x+a.width));
                if (m->edges&WM_BOTTOM) bottom=clamp64((int64_t)bottom+dy,r.y+WM_MIN_HEIGHT,(int32_t)(a.y+a.height));
                r.width=(uint32_t)(right-r.x);r.height=(uint32_t)(bottom-r.y);
            }
            w->rect=w->normal=r;
        }
        if (released) {
            struct wm_hit hit=wm_hit_test(m,x,y);enum wm_part part=m->capture_part;uint64_t id=m->capture;m->capture=0;
            if (hit.id==id && hit.part==part) {
                if (part==WM_BUTTON_CLOSE) (void)wm_apply(m,0,id,WM_CLOSE,0,0);
                if (part==WM_BUTTON_MINIMIZE) (void)wm_apply(m,0,id,WM_MINIMIZE,0,0);
                if (part==WM_BUTTON_MAXIMIZE) (void)wm_apply(m,0,id,w->state==WM_MAXIMIZED ? WM_RESTORE:WM_MAXIMIZE,0,0);
            }
            m->capture_part=WM_NONE;m->edges=0;
        }
        return true;
    }
    struct wm_hit hit=wm_hit_test(m,x,y);
    if (!pressed || !hit.id) return false;
    struct wm_window *w=find(m,hit.id);front(m,w);
    if (hit.part==WM_CONTENT) return false;
    m->capture=hit.id;m->capture_part=hit.part;m->edges=hit.edges;m->anchor_x=x;m->anchor_y=y;m->drag_start=w->rect;return true;
}
size_t wm_dock_entries(const struct window_manager *m,struct wm_dock_entry *out,size_t capacity) {
    if (!m || (!out && capacity)) return 0;
    size_t count=0;
    for (unsigned int i=0;i<WM_MAX;++i) if (m->windows[i].id) {
        const struct wm_window *w=&m->windows[i];if (count<capacity) out[count]=(struct wm_dock_entry){w->id,w->pid,w->endpoint,w->icon,w->state==WM_MINIMIZED,m->focus==w->id};++count;
    }
    return count;
}
struct gfx_rect wm_content(const struct wm_window *w) { return w ? (struct gfx_rect){w->rect.x+1,w->rect.y+WM_TITLE_HEIGHT,w->rect.width-2,w->rect.height-WM_TITLE_HEIGHT-1}:(struct gfx_rect){0}; }
