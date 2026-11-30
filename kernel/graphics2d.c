#include <graphics2d.h>
#include <runtime.h>

struct box { int64_t x0, y0, x1, y1; };
static int64_t minimum(int64_t a, int64_t b) { return a < b ? a : b; }
static int64_t maximum(int64_t a, int64_t b) { return a > b ? a : b; }
static struct box intersect(struct box a, struct box b) {
    return (struct box){maximum(a.x0,b.x0),maximum(a.y0,b.y0),minimum(a.x1,b.x1),minimum(a.y1,b.y1)};
}
static bool empty(struct box b) { return b.x0 >= b.x1 || b.y0 >= b.y1; }
static struct box rectangle(struct gfx_rect r) { return (struct box){r.x,r.y,(int64_t)r.x+r.width,(int64_t)r.y+r.height}; }
static bool rect_valid(struct gfx_rect r) { return r.width <= GFX_MAX_DIMENSION && r.height <= GFX_MAX_DIMENSION; }
bool gfx_surface_valid(const struct gfx_surface *s) {
    if (!s || !s->pixels || !s->width || !s->height || s->width > GFX_MAX_DIMENSION || s->height > GFX_MAX_DIMENSION ||
        s->format < GFX_XRGB8888 || s->format > GFX_ABGR8888 || s->pitch < s->width*4 ||
        s->pitch > SIZE_MAX/s->height) return false;
    size_t used=s->pitch*s->height;
    return s->bytes >= used && (uintptr_t)s->pixels <= UINTPTR_MAX-used;
}
static bool context_valid(const struct gfx_context *c) {
    return c && gfx_surface_valid(&c->surface) && c->clip.x >= 0 && c->clip.y >= 0 &&
        (uint64_t)c->clip.x+c->clip.width <= c->surface.width &&
        (uint64_t)c->clip.y+c->clip.height <= c->surface.height;
}
bool gfx_context_init(struct gfx_context *c, const struct gfx_surface *s) {
    if (!c || !gfx_surface_valid(s)) return false;
    *c=(struct gfx_context){*s,{0,0,(uint32_t)s->width,(uint32_t)s->height}};
    return true;
}
bool gfx_set_clip(struct gfx_context *c, struct gfx_rect r) {
    if (!c || !gfx_surface_valid(&c->surface) || !rect_valid(r)) return false;
    struct box b=intersect(rectangle(r),(struct box){0,0,c->surface.width,c->surface.height});
    c->clip=empty(b) ? (struct gfx_rect){0,0,0,0} : (struct gfx_rect){(int32_t)b.x0,(int32_t)b.y0,(uint32_t)(b.x1-b.x0),(uint32_t)(b.y1-b.y0)};
    return true;
}
static uint8_t *pixel(const struct gfx_surface *s, size_t x, size_t y) { return s->pixels+y*s->pitch+x*4; }
static bool bgr(enum gfx_format f) { return f==GFX_XBGR8888 || f==GFX_ABGR8888; }
static bool alpha(enum gfx_format f) { return f==GFX_ARGB8888 || f==GFX_ABGR8888; }
static uint32_t read_pixel(const struct gfx_surface *s, size_t x, size_t y) {
    const uint8_t *p=pixel(s,x,y);
    return (uint32_t)(alpha(s->format) ? p[3]:255)<<24 | (uint32_t)p[bgr(s->format) ? 0:2]<<16 |
        (uint32_t)p[1]<<8 | p[bgr(s->format) ? 2:0];
}
static void encode(enum gfx_format f, uint32_t color, uint8_t out[4]) {
    out[bgr(f) ? 0:2]=(uint8_t)(color>>16); out[1]=(uint8_t)(color>>8);
    out[bgr(f) ? 2:0]=(uint8_t)color; out[3]=alpha(f) ? (uint8_t)(color>>24):0;
}
static void replace(const struct gfx_surface *s, size_t x, size_t y, uint32_t color) {
    uint8_t out[4]; encode(s->format,color,out); memcpy(pixel(s,x,y),out,4);
}
static void over(const struct gfx_surface *s, size_t x, size_t y, uint32_t color, unsigned int coverage) {
    unsigned int sa=((color>>24)*coverage+127)/255;
    if (!sa) return;
    if (sa==255) { replace(s,x,y,color); return; }
    uint32_t old=read_pixel(s,x,y); unsigned int da=old>>24, denominator=sa*255+da*(255-sa);
    uint32_t out=((denominator+127)/255)<<24;
    for (unsigned int shift=0; shift<24; shift+=8) {
        unsigned int numerator=((color>>shift)&255)*sa*255+((old>>shift)&255)*da*(255-sa);
        out|=((numerator+denominator/2)/denominator)<<shift;
    }
    replace(s,x,y,out);
}
bool gfx_get_pixel(const struct gfx_surface *s, int32_t x, int32_t y, uint32_t *out) {
    if (!out || !gfx_surface_valid(s) || x<0 || y<0 || (size_t)x>=s->width || (size_t)y>=s->height) return false;
    *out=read_pixel(s,(size_t)x,(size_t)y); return true;
}
bool gfx_put_pixel(struct gfx_context *c, int32_t x, int32_t y, uint32_t color) {
    if (!context_valid(c)) return false;
    struct box b=rectangle(c->clip);
    if (x>=b.x0 && x<b.x1 && y>=b.y0 && y<b.y1) over(&c->surface,(size_t)x,(size_t)y,color,255);
    return true;
}
/* Pack opaque/copy colors once per span; four pixels per iteration, no alignment assumption. */
static void span(const struct gfx_surface *s, size_t x, size_t y, size_t count, uint32_t color, bool copy) {
    if (copy || color>>24==255) {
        uint8_t pattern[16]; encode(s->format,color,pattern);
        for (unsigned int i=1;i<4;++i) memcpy(pattern+4*i,pattern,4);
        uint8_t *p=pixel(s,x,y);
        while (count>=4) { memcpy(p,pattern,16); p+=16; count-=4; }
        while (count--) { memcpy(p,pattern,4); p+=4; }
    } else if (color>>24) for (size_t i=0;i<count;++i) over(s,x+i,y,color,255);
}
static bool fill(struct gfx_context *c, struct gfx_rect r, uint32_t color, bool copy) {
    if (!context_valid(c) || !rect_valid(r)) return false;
    struct box b=intersect(rectangle(r),rectangle(c->clip));
    if (!empty(b)) for (int64_t y=b.y0;y<b.y1;++y) span(&c->surface,(size_t)b.x0,(size_t)y,(size_t)(b.x1-b.x0),color,copy);
    return true;
}
bool gfx_clear(struct gfx_context *c, uint32_t color) { return context_valid(c) && fill(c,c->clip,color,true); }
bool gfx_fill_rect(struct gfx_context *c, struct gfx_rect r, uint32_t color) { return fill(c,r,color,false); }
bool gfx_rect_outline(struct gfx_context *c, struct gfx_rect r, uint32_t color) {
    if (!context_valid(c) || !rect_valid(r)) return false;
    struct box b=intersect(rectangle(r),rectangle(c->clip));
    if (empty(b)) return true;
    /* Iterate the clipped box, so even extreme offscreen coordinates are bounded. */
    for (int64_t y=b.y0;y<b.y1;++y) {
        if (y==r.y || y==(int64_t)r.y+r.height-1) span(&c->surface,(size_t)b.x0,(size_t)y,(size_t)(b.x1-b.x0),color,false);
        else {
            if (r.x>=b.x0 && r.x<b.x1) over(&c->surface,(size_t)r.x,(size_t)y,color,255);
            int64_t right=(int64_t)r.x+r.width-1;
            if (right!=r.x && right>=b.x0 && right<b.x1) over(&c->surface,(size_t)right,(size_t)y,color,255);
        }
    }
    return true;
}
static unsigned int outcode(struct box b, int64_t x, int64_t y) {
    return (x<b.x0 ? 1u:0u) | (x>=b.x1 ? 2u:0u) | (y<b.y0 ? 4u:0u) | (y>=b.y1 ? 8u:0u);
}
/* Inputs are differences of int32 coordinates: unsigned products fit in uint64. */
static int64_t multiply_divide(int64_t a, int64_t b, int64_t d) {
    uint64_t aa=(uint64_t)(a<0 ? -a:a), bb=(uint64_t)(b<0 ? -b:b), dd=(uint64_t)(d<0 ? -d:d);
    int64_t result=(int64_t)(aa*bb/dd);
    return ((a<0)^(b<0)^(d<0)) ? -result:result;
}
bool gfx_line(struct gfx_context *c, int32_t ax, int32_t ay, int32_t bx, int32_t by, uint32_t color) {
    if (!context_valid(c)) return false;
    struct box b=rectangle(c->clip); if (empty(b)) return true;
    int64_t x0=ax,y0=ay,x1=bx,y1=by;
    bool accepted=false;
    for (unsigned int tries=0;tries<16;++tries) {
        unsigned int a=outcode(b,x0,y0), z=outcode(b,x1,y1);
        if (!(a|z)) { accepted=true; break; }
        if (a&z) return true;
        unsigned int code=a ? a:z; int64_t x,y;
        if (code&12) { y=(code&4) ? b.y0:b.y1-1; x=x0+multiply_divide(x1-x0,y-y0,y1-y0); }
        else { x=(code&1) ? b.x0:b.x1-1; y=y0+multiply_divide(y1-y0,x-x0,x1-x0); }
        if (a) { x0=x;y0=y; } else { x1=x;y1=y; }
    }
    if (!accepted) return false;
    int64_t dx=x1>x0 ? x1-x0:x0-x1, dy=-(y1>y0 ? y1-y0:y0-y1), sx=x0<x1 ? 1:-1, sy=y0<y1 ? 1:-1, error=dx+dy;
    for (;;) {
        over(&c->surface,(size_t)x0,(size_t)y0,color,255);
        if (x0==x1 && y0==y1) break;
        int64_t twice=2*error;
        if (twice>=dy) { error+=dy;x0+=sx; }
        if (twice<=dx) { error+=dx;y0+=sy; }
    }
    return true;
}

enum shape { ELLIPSE, CIRCLE, ROUND_RECT };
/* Sample coordinates are eighth-pixels, relative to the bounding box.
 * With dimensions <=8192, all products below fit signed 64 bits. */
static bool inside(enum shape kind, int64_t x, int64_t y, int64_t w, int64_t h, int64_t radius) {
    if (w<=0 || h<=0 || x<0 || y<0 || x>=w*8 || y>=h*8) return false;
    if (kind==ROUND_RECT) {
        int64_t r=minimum(radius,minimum(w,h)/2)*8;
        if (!r || (x>=r && x<w*8-r) || (y>=r && y<h*8-r)) return true;
        int64_t dx=x<r ? r-x:x-(w*8-r), dy=y<r ? r-y:y-(h*8-r);
        return dx*dx+dy*dy<=r*r;
    }
    int64_t rx=4*(kind==CIRCLE ? w-1:w), ry=4*(kind==CIRCLE ? h-1:h);
    int64_t dx=x-4*w,dy=y-4*h;
    if (!rx || !ry) return dx==0 && dy==0;
    if (dx<=-rx || dx>=rx || dy<=-ry || dy>=ry) {
        if (dx < -rx || dx > rx || dy < -ry || dy > ry) return false;
    }
    return dx*dx*ry*ry <= rx*rx*(ry*ry-dy*dy);
}
static unsigned int coverage(enum shape kind, int64_t x, int64_t y, int64_t w, int64_t h, int64_t radius, bool filled, bool aa) {
    unsigned int hits=0,n=aa ? 4:1;
    for (unsigned int j=0;j<n;++j) for (unsigned int i=0;i<n;++i) {
        int64_t px=8*x+(aa ? 2*i+1:4), py=8*y+(aa ? 2*j+1:4);
        bool outer=inside(kind,px,py,w,h,radius);
        bool inner=!filled && inside(kind,px-8,py-8,w-2,h-2,radius>0 ? radius-1:0);
        if (outer && !inner) ++hits;
    }
    return (hits*255+n*n/2)/(n*n);
}
static bool shape_draw(struct gfx_context *c, struct gfx_rect r, uint32_t radius, uint32_t color, bool filled, bool aa, enum shape kind) {
    if (!context_valid(c) || !rect_valid(r)) return false;
    struct box b=intersect(rectangle(r),rectangle(c->clip));
    if (!empty(b)) for (int64_t y=b.y0;y<b.y1;++y) for (int64_t x=b.x0;x<b.x1;++x)
        over(&c->surface,(size_t)x,(size_t)y,color,coverage(kind,x-r.x,y-r.y,r.width,r.height,radius,filled,aa));
    return true;
}
bool gfx_ellipse(struct gfx_context *c, struct gfx_rect r, uint32_t color, bool filled, bool aa) { return shape_draw(c,r,0,color,filled,aa,ELLIPSE); }
bool gfx_circle(struct gfx_context *c, int32_t x, int32_t y, uint32_t radius, uint32_t color, bool filled, bool aa) {
    if (radius>(GFX_MAX_DIMENSION-1)/2) return false;
    int64_t left=(int64_t)x-radius,top=(int64_t)y-radius;
    if (left<INT32_MIN || top<INT32_MIN) return context_valid(c); /* Entire circle is offscreen. */
    if (!radius) return gfx_put_pixel(c,x,y,color);
    return shape_draw(c,(struct gfx_rect){(int32_t)left,(int32_t)top,2*radius+1,2*radius+1},radius,color,filled,aa,CIRCLE);
}
bool gfx_round_rect(struct gfx_context *c, struct gfx_rect r, uint32_t radius, uint32_t color, bool filled, bool aa) {
    if (radius>GFX_MAX_DIMENSION) return false;
    radius=(uint32_t)minimum(radius,minimum(r.width,r.height)/2);
    return shape_draw(c,r,radius,color,filled,aa,ROUND_RECT);
}
static uint32_t interpolate(uint32_t a, uint32_t b, size_t at, size_t distance) {
    if (!distance) return a;
    uint32_t out=0;
    for (unsigned int shift=0;shift<32;shift+=8)
        out|=(uint32_t)((((a>>shift)&255)*(distance-at)+((b>>shift)&255)*at+distance/2)/distance)<<shift;
    return out;
}
bool gfx_gradient(struct gfx_context *c, struct gfx_rect r, uint32_t start, uint32_t end, bool vertical) {
    if (!context_valid(c) || !rect_valid(r)) return false;
    struct box b=intersect(rectangle(r),rectangle(c->clip)); if (empty(b)) return true;
    for (int64_t y=b.y0;y<b.y1;++y) {
        if (vertical) span(&c->surface,(size_t)b.x0,(size_t)y,(size_t)(b.x1-b.x0),interpolate(start,end,(size_t)(y-r.y),r.height-1),false);
        else for (int64_t x=b.x0;x<b.x1;++x) over(&c->surface,(size_t)x,(size_t)y,interpolate(start,end,(size_t)(x-r.x),r.width-1),255);
    }
    return true;
}
static bool overlaps(const struct gfx_surface *a, const struct gfx_surface *b) {
    uintptr_t p=(uintptr_t)a->pixels,q=(uintptr_t)b->pixels;
    return p<q+b->pitch*b->height && q<p+a->pitch*a->height;
}
bool gfx_blit(struct gfx_context *c, int32_t dx, int32_t dy, const struct gfx_surface *s, struct gfx_rect r, enum gfx_blend mode) {
    if (!context_valid(c) || !gfx_surface_valid(s) || !rect_valid(r) || (mode!=GFX_COPY && mode!=GFX_SOURCE_OVER)) return false;
    bool alias=overlaps(&c->surface,s);
    if (alias && (mode!=GFX_COPY || c->surface.format!=s->format || c->surface.pitch!=s->pitch)) return false;
    /* Clip offsets, preserving source/destination correspondence. */
    struct box offsets={0,0,r.width,r.height},clip=rectangle(c->clip);
    offsets=intersect(offsets,(struct box){-(int64_t)r.x,-(int64_t)r.y,(int64_t)s->width-r.x,(int64_t)s->height-r.y});
    offsets=intersect(offsets,(struct box){clip.x0-dx,clip.y0-dy,clip.x1-dx,clip.y1-dy});
    if (empty(offsets)) return true;
    size_t sx=(size_t)(r.x+offsets.x0), sy=(size_t)(r.y+offsets.y0), tx=(size_t)(dx+offsets.x0), ty=(size_t)(dy+offsets.y0);
    size_t width=(size_t)(offsets.x1-offsets.x0),height=(size_t)(offsets.y1-offsets.y0);
    if (mode==GFX_COPY && c->surface.format==s->format) {
        bool reverse=alias && (uintptr_t)pixel(&c->surface,tx,ty)>(uintptr_t)pixel(s,sx,sy);
        for (size_t i=0;i<height;++i) {
            size_t row=reverse ? height-i-1:i;
            memmove(pixel(&c->surface,tx,ty+row),pixel(s,sx,sy+row),width*4);
        }
    } else for (size_t y=0;y<height;++y) for (size_t x=0;x<width;++x) {
        uint32_t color=read_pixel(s,sx+x,sy+y);
        if (mode==GFX_COPY) replace(&c->surface,tx+x,ty+y,color); else over(&c->surface,tx+x,ty+y,color,255);
    }
    return true;
}
bool gfx_resize(struct gfx_context *c, const struct gfx_surface *s) {
    if (!context_valid(c) || !gfx_surface_valid(s) || overlaps(&c->surface,s)) return false;
    struct box b=rectangle(c->clip);
    for (int64_t y=b.y0;y<b.y1;++y) for (int64_t x=b.x0;x<b.x1;++x)
        replace(&c->surface,(size_t)x,(size_t)y,read_pixel(s,(size_t)x*s->width/c->surface.width,(size_t)y*s->height/c->surface.height));
    return true;
}
static bool shadow_box(const struct gfx_context *c, struct gfx_rect r, uint32_t radius, uint32_t blur, int32_t dx, int32_t dy, struct box *visible, size_t *w, size_t *h) {
    if (!context_valid(c) || !rect_valid(r) || !r.width || !r.height || radius>GFX_MAX_DIMENSION || blur>GFX_MAX_BLUR) return false;
    struct box b=rectangle(r); b.x0+=(int64_t)dx-blur; b.y0+=(int64_t)dy-blur; b.x1+=(int64_t)dx+blur; b.y1+=(int64_t)dy+blur;
    *visible=intersect(b,rectangle(c->clip));
    if (empty(*visible)) { *w=*h=0; return true; }
    *w=(size_t)(visible->x1-visible->x0)+2*blur; *h=(size_t)(visible->y1-visible->y0)+2*blur;
    return *h<=SIZE_MAX/ *w && *w* *h<=SIZE_MAX/2;
}
size_t gfx_shadow_scratch(const struct gfx_context *c, struct gfx_rect r, uint32_t radius, uint32_t blur, int32_t dx, int32_t dy) {
    struct box v; size_t w,h;
    if (!shadow_box(c,r,radius,blur,dx,dy,&v,&w,&h)) return 0;
    return w*h*2;
}
bool gfx_shadow(struct gfx_context *c, struct gfx_rect r, uint32_t radius, uint32_t blur, int32_t dx, int32_t dy, uint32_t color, void *scratch, size_t bytes) {
    struct box v; size_t w,h;
    if (!shadow_box(c,r,radius,blur,dx,dy,&v,&w,&h)) return false;
    if (!w || !h) return true;
    size_t plane=w*h,needed=2*plane; uintptr_t start=(uintptr_t)scratch,dest=(uintptr_t)c->surface.pixels;
    if (!scratch || bytes<needed || start>UINTPTR_MAX-needed ||
        (start<dest+c->surface.pitch*c->surface.height && dest<start+needed)) return false;
    uint8_t *mask=scratch,*horizontal=mask+plane;
    int64_t ox=v.x0-blur,oy=v.y0-blur,rx=(int64_t)r.x+dx,ry=(int64_t)r.y+dy;
    for (size_t y=0;y<h;++y) for (size_t x=0;x<w;++x) {
        int64_t px=ox+(int64_t)x-rx,py=oy+(int64_t)y-ry;
        mask[y*w+x]=inside(ROUND_RECT,px*8+4,py*8+4,r.width,r.height,radius) ? 255:0;
    }
    size_t vw=(size_t)(v.x1-v.x0),vh=(size_t)(v.y1-v.y0),diameter=2*blur+1;
    /* Sliding box filter O(area), not O(area*blur^2). Halo is independent of clip. */
    for (size_t y=0;y<h;++y) {
        unsigned int sum=0;
        for (size_t x=0;x<diameter;++x) sum+=mask[y*w+x];
        for (size_t x=0;x<vw;++x) {
            horizontal[y*w+x+blur]=(uint8_t)((sum+diameter/2)/diameter);
            if (x+1<vw) sum=sum-mask[y*w+x]+mask[y*w+x+diameter];
        }
    }
    for (size_t x=0;x<vw;++x) {
        unsigned int sum=0;
        for (size_t y=0;y<diameter;++y) sum+=horizontal[y*w+x+blur];
        for (size_t y=0;y<vh;++y) {
            over(&c->surface,(size_t)v.x0+x,(size_t)v.y0+y,color,(unsigned int)((sum+diameter/2)/diameter));
            if (y+1<vh) sum=sum-horizontal[y*w+x+blur]+horizontal[(y+diameter)*w+x+blur];
        }
    }
    return true;
}
