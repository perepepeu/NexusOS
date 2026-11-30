#include <graphics_cursor.h>
static bool shape_valid(enum gfx_cursor_shape shape) { return shape>=GFX_CURSOR_ARROW && shape<GFX_CURSOR_SHAPES; }
bool gfx_cursor_valid(const struct gfx_cursor *c) {
    return c && c->width && c->height && c->width<=INT32_MAX && c->height<=INT32_MAX && c->x>=0 && c->y>=0 &&
        (uint32_t)c->x<c->width && (uint32_t)c->y<c->height && shape_valid(c->shape) &&
        c->hotspot_x<GFX_CURSOR_SIZE && c->hotspot_y<GFX_CURSOR_SIZE && !(c->buttons&~7u) && c->phase<8;
}
bool gfx_cursor_init(struct gfx_cursor *c,uint32_t w,uint32_t h) {
    if (!c || !w || !h || w>INT32_MAX || h>INT32_MAX) return false;
    *c=(struct gfx_cursor){.width=w,.height=h,.x=(int32_t)(w/2),.y=(int32_t)(h/2),.shape=GFX_CURSOR_ARROW,.hotspot_x=2,.hotspot_y=2};return true;
}
bool gfx_cursor_move(struct gfx_cursor *c,int32_t x,int32_t y,uint8_t buttons) {
    if (!gfx_cursor_valid(c) || (buttons&~7u)) return false;
    c->x=x<0 ? 0:(uint32_t)x>=c->width ? (int32_t)c->width-1:x;
    c->y=y<0 ? 0:(uint32_t)y>=c->height ? (int32_t)c->height-1:y;c->buttons=buttons;return true;
}
bool gfx_cursor_mouse(struct gfx_cursor *c,const struct mouse_event *event) { return event && gfx_cursor_move(c,event->x,event->y,event->buttons); }
bool gfx_cursor_style(struct gfx_cursor *c,enum gfx_cursor_shape shape) {
    if (!gfx_cursor_valid(c) || !shape_valid(shape)) return false;
    c->shape=shape;c->hotspot_x=c->hotspot_y=shape==GFX_CURSOR_ARROW ? 2:11;c->phase=0;return true;
}
bool gfx_cursor_hotspot(struct gfx_cursor *c,unsigned int x,unsigned int y) {
    if (!gfx_cursor_valid(c) || x>=GFX_CURSOR_SIZE || y>=GFX_CURSOR_SIZE) return false;
    c->hotspot_x=(uint8_t)x;c->hotspot_y=(uint8_t)y;return true;
}
bool gfx_cursor_show(struct gfx_cursor *c,bool show) { if (!gfx_cursor_valid(c)) return false;c->visible=show;return true; }
bool gfx_cursor_same_visual(const struct gfx_cursor *a,const struct gfx_cursor *b) {
    if (!gfx_cursor_valid(a) || !gfx_cursor_valid(b) || a->visible!=b->visible) return false;
    if (!a->visible) return true;
    return a->x==b->x && a->y==b->y && a->shape==b->shape && a->hotspot_x==b->hotspot_x && a->hotspot_y==b->hotspot_y &&
        (a->shape!=GFX_CURSOR_WAIT || a->phase==b->phase);
}
struct gfx_rect gfx_cursor_bounds(const struct gfx_cursor *c) {
    if (!gfx_cursor_valid(c) || !c->visible) return (struct gfx_rect){0};
    return (struct gfx_rect){c->x-c->hotspot_x,c->y-c->hotspot_y,GFX_CURSOR_SIZE,GFX_CURSOR_SIZE};
}
struct segment { int32_t x0,y0,x1,y1; };
static void paths(struct gfx_context *c,const struct segment *segments,size_t count) {
    for (int dy=-1;dy<=1;++dy) for (int dx=-1;dx<=1;++dx) for (size_t i=0;i<count;++i)
        (void)gfx_line(c,segments[i].x0+dx,segments[i].y0+dy,segments[i].x1+dx,segments[i].y1+dy,0xff101216);
    for (size_t i=0;i<count;++i) (void)gfx_line(c,segments[i].x0,segments[i].y0,segments[i].x1,segments[i].y1,0xffe8ebef);
}
bool gfx_cursor_raster(enum gfx_cursor_shape shape,unsigned int phase,const struct gfx_surface *surface) {
    if (!shape_valid(shape) || phase>=8 || !gfx_surface_valid(surface) || surface->width!=24 || surface->height!=24 ||
        (surface->format!=GFX_ARGB8888 && surface->format!=GFX_ABGR8888)) return false;
    struct gfx_context c;(void)gfx_context_init(&c,surface);(void)gfx_clear(&c,0);
    if (shape==GFX_CURSOR_ARROW) {
        /* Own stepped Nexus arrow: graphite border, silver face, cyan notch. */
        static const char *const rows[]={"#","##","#o#","#oo#","#ooo#","#oooo#","#ooooo#","#oooooo#","#ooooooo#",
            "#oooooooo#","#oooo######","#oo#b#","#o#b#","##bb#",".#bb#","..#bb#","..#bb#","...##"};
        for (unsigned int y=0;y<sizeof rows/sizeof rows[0];++y) for (unsigned int x=0;rows[y][x];++x) {
            char pixel=rows[y][x];if (pixel!='.') (void)gfx_put_pixel(&c,(int32_t)x+2,(int32_t)y+2,
                pixel=='#' ? 0xff101216:pixel=='b' ? 0xff80b8d9:0xffe8ebef);
        }
    } else if (shape==GFX_CURSOR_TEXT) {
        const struct segment segments[]={{11,4,11,19},{7,4,16,4},{7,19,16,19}};paths(&c,segments,3);
        (void)gfx_put_pixel(&c,11,11,0xff80b8d9);
    } else if (shape==GFX_CURSOR_WAIT) {
        static const int32_t points[8][2]={{11,4},{16,6},{18,11},{16,16},{11,18},{6,16},{4,11},{6,6}};
        for (unsigned int i=0;i<8;++i) {
            unsigned int age=(i+8-phase)%8;uint32_t color=age==0 ? 0xff80b8d9:age<3 ? 0xffe8ebef:age<5 ? 0xffb8bec7:0xff727983;
            (void)gfx_circle(&c,points[i][0],points[i][1],2,0xff101216,true,true);
            (void)gfx_circle(&c,points[i][0],points[i][1],1,color,true,false);
        }
    } else {
        static const struct segment horizontal[]={{3,11,20,11},{3,11,7,7},{3,11,7,15},{20,11,16,7},{20,11,16,15}};
        static const struct segment vertical[]={{11,3,11,20},{11,3,7,7},{11,3,15,7},{11,20,7,16},{11,20,15,16}};
        static const struct segment nwse[]={{4,4,19,19},{4,4,4,10},{4,4,10,4},{19,19,13,19},{19,19,19,13}};
        static const struct segment nesw[]={{19,4,4,19},{19,4,13,4},{19,4,19,10},{4,19,4,13},{4,19,10,19}};
        paths(&c,shape==GFX_CURSOR_RESIZE_H ? horizontal:shape==GFX_CURSOR_RESIZE_V ? vertical:shape==GFX_CURSOR_RESIZE_NW_SE ? nwse:nesw,5);
        (void)gfx_fill_rect(&c,(struct gfx_rect){11,11,2,2},0xff80b8d9);
    }
    return true;
}
bool gfx_cursor_draw(struct gfx_context *context,const struct gfx_cursor *cursor) {
    if (!gfx_cursor_valid(cursor) || !context) return false;
    if (!cursor->visible) return true;
    uint8_t pixels[GFX_CURSOR_BYTES];struct gfx_surface sprite={pixels,sizeof pixels,24,24,96,GFX_ARGB8888};
    if (!gfx_cursor_raster(cursor->shape,cursor->phase,&sprite)) return false;
    struct gfx_rect b=gfx_cursor_bounds(cursor);
    return gfx_blit(context,b.x,b.y,&sprite,(struct gfx_rect){0,0,24,24},GFX_SOURCE_OVER);
}
