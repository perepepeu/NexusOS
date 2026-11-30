#include <graphics_assets.h>
#include <runtime.h>
static uint16_t le16(const uint8_t *p) { return (uint16_t)p[0]|(uint16_t)p[1]<<8; }
static uint32_t le32(const uint8_t *p) { return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24; }
static int64_t signed32(uint32_t n) { return n&0x80000000u ? (int64_t)n-0x100000000ll:n; }
static bool span(const void *data,size_t bytes) { return data && (uintptr_t)data<=UINTPTR_MAX-bytes; }
static bool memory_valid(const struct gfx_asset_memory *m) { return m && m->allocate && m->release; }
enum gfx_asset_result gfx_bmp_open(struct gfx_bmp_view *out,const void *data,size_t bytes) {
    if (!out || !span(data,bytes)) return GFX_ASSET_ARGUMENT;
    if (bytes>GFX_BMP_MAX_FILE) return GFX_ASSET_LIMIT;
    if (bytes<54) return GFX_ASSET_TRUNCATED;
    const uint8_t *p=data;
    if (p[0]!='B' || p[1]!='M' || le16(p+6) || le16(p+8) || le32(p+2)!=bytes) return GFX_ASSET_FORMAT;
    if (le32(p+14)!=40 || le32(p+30)!=0 || (le16(p+28)!=24 && le16(p+28)!=32) || le32(p+46) || le32(p+50)) return GFX_ASSET_UNSUPPORTED;
    if (le16(p+26)!=1) return GFX_ASSET_FORMAT;
    int64_t w=signed32(le32(p+18)),h=signed32(le32(p+22));bool top=h<0;if (top) h=-h;
    if (w<=0 || !h) return GFX_ASSET_FORMAT;
    if (w>GFX_BMP_MAX_DIMENSION || h>GFX_BMP_MAX_DIMENSION || (uint64_t)w*(uint64_t)h>GFX_BMP_MAX_DECODED/4) return GFX_ASSET_LIMIT;
    size_t bpp=le16(p+28)/8,stride=((size_t)w*bpp+3)&~(size_t)3,offset=le32(p+10),payload=stride*(size_t)h;
    if (offset<54) return GFX_ASSET_FORMAT;
    if (offset>bytes || payload>bytes-offset) return GFX_ASSET_TRUNCATED;
    if (le32(p+34) && le32(p+34)!=payload) return GFX_ASSET_FORMAT;
    *out=(struct gfx_bmp_view){p+offset,(size_t)w,(size_t)h,stride,bpp,top};return GFX_ASSET_OK;
}
static enum gfx_asset_result font_error(enum font_result e) {
    return e==FONT_LIMIT ? GFX_ASSET_LIMIT:e==FONT_TRUNCATED ? GFX_ASSET_TRUNCATED:GFX_ASSET_FORMAT;
}
static enum gfx_asset_result font_owned(struct gfx_font_resource *out,void *data,size_t bytes,const struct gfx_asset_memory *m,void *context) {
    struct bitmap_font font;enum font_result error=psf2_open(&font,data,bytes);
    if (error!=FONT_OK) { m->release(context,data);return font_error(error); }
    struct font_alias *aliases=font.alias_count ? m->allocate(context,font.alias_count*sizeof *aliases):NULL;
    if (font.alias_count && !aliases) { m->release(context,data);return GFX_ASSET_MEMORY; }
    error=psf2_index(&font,aliases,font.alias_count);
    if (error!=FONT_OK) { if (aliases) m->release(context,aliases);m->release(context,data);return font_error(error); }
    *out=(struct gfx_font_resource){font,data,aliases,*m,context};return GFX_ASSET_OK;
}
enum gfx_asset_result gfx_font_open_memory(struct gfx_font_resource *out,const void *data,size_t bytes,const struct gfx_asset_memory *m,void *context) {
    if (!out || out->data || !memory_valid(m) || !span(data,bytes)) return GFX_ASSET_ARGUMENT;
    if (bytes>FONT_FILE_MAX) return GFX_ASSET_LIMIT;
    struct bitmap_font candidate;enum font_result e=psf2_open(&candidate,data,bytes);if (e!=FONT_OK) return font_error(e);
    void *copy=m->allocate(context,bytes);if (!copy) return GFX_ASSET_MEMORY;
    memcpy(copy,data,bytes);return font_owned(out,copy,bytes,m,context);
}
enum gfx_asset_result gfx_image_open_memory(struct gfx_image_resource *out,const void *data,size_t bytes,const struct gfx_asset_memory *m,void *context) {
    if (!out || out->surface.pixels || !memory_valid(m)) return GFX_ASSET_ARGUMENT;
    struct gfx_bmp_view bmp;enum gfx_asset_result error=gfx_bmp_open(&bmp,data,bytes);if (error!=GFX_ASSET_OK) return error;
    size_t size=bmp.width*bmp.height*4;uint8_t *pixels=m->allocate(context,size);if (!pixels) return GFX_ASSET_MEMORY;
    for (size_t y=0;y<bmp.height;++y) {
        const uint8_t *row=bmp.pixels+(bmp.top_down ? y:bmp.height-y-1)*bmp.stride;
        for (size_t x=0;x<bmp.width;++x) {
            const uint8_t *from=row+x*bmp.bytes_per_pixel;uint8_t *to=pixels+(y*bmp.width+x)*4;
            to[0]=from[0];to[1]=from[1];to[2]=from[2];to[3]=255; /* BI_RGB high byte is never inferred as alpha. */
        }
    }
    *out=(struct gfx_image_resource){.surface={pixels,size,bmp.width,bmp.height,bmp.width*4,GFX_ARGB8888},.memory=*m,.context=context};return GFX_ASSET_OK;
}
static enum gfx_asset_result read_file(const char *path,size_t limit,const struct gfx_asset_memory *m,const struct gfx_asset_files *f,void *context,void **out,size_t *bytes) {
    if (!path || !memory_valid(m) || !f || !f->open || !f->read || !f->close) return GFX_ASSET_ARGUMENT;
    size_t path_bytes=0;while (path_bytes<256 && path[path_bytes]) ++path_bytes;
    if (!path_bytes || path_bytes==256) return GFX_ASSET_ARGUMENT;
    uint64_t handle=0;size_t length=0;if (!f->open(context,path,&handle,&length)) return GFX_ASSET_IO;
    enum gfx_asset_result result=GFX_ASSET_OK;void *data=NULL;
    if (!length || length>limit) result=GFX_ASSET_LIMIT;
    else if (!(data=m->allocate(context,length))) result=GFX_ASSET_MEMORY;
    if (result==GFX_ASSET_OK) for (size_t at=0;at<length;) {
        size_t request=length-at;if (request>4096) request=4096;size_t count=0;
        if (!f->read(context,handle,(uint8_t *)data+at,request,&count) || !count || count>request) { result=GFX_ASSET_IO;break; }
        at+=count;
    }
    if (result==GFX_ASSET_OK) { uint8_t extra;size_t count=0;if (!f->read(context,handle,&extra,1,&count) || count) result=GFX_ASSET_IO; }
    if (!f->close(context,handle)) result=GFX_ASSET_IO;
    if (result!=GFX_ASSET_OK) { if (data) m->release(context,data);return result; }
    *out=data;*bytes=length;return GFX_ASSET_OK;
}
enum gfx_asset_result gfx_font_load(struct gfx_font_resource *out,const char *path,const struct gfx_asset_memory *m,const struct gfx_asset_files *f,void *context) {
    if (!out || out->data) return GFX_ASSET_ARGUMENT;
    void *data=NULL;size_t bytes=0;enum gfx_asset_result e=read_file(path,FONT_FILE_MAX,m,f,context,&data,&bytes);
    return e==GFX_ASSET_OK ? font_owned(out,data,bytes,m,context):e;
}
enum gfx_asset_result gfx_image_load(struct gfx_image_resource *out,const char *path,const struct gfx_asset_memory *m,const struct gfx_asset_files *f,void *context) {
    if (!out || out->surface.pixels) return GFX_ASSET_ARGUMENT;
    void *data=NULL;size_t bytes=0;enum gfx_asset_result e=read_file(path,GFX_BMP_MAX_FILE,m,f,context,&data,&bytes);
    if (e!=GFX_ASSET_OK) return e;
    e=gfx_image_open_memory(out,data,bytes,m,context);m->release(context,data);return e;
}
void gfx_font_release(struct gfx_font_resource *font) {
    if (!font || !font->data) return;
    struct gfx_font_resource old=*font;*font=(struct gfx_font_resource){0};
    if (old.aliases) old.memory.release(old.context,old.aliases);
    old.memory.release(old.context,old.data);
}
void gfx_image_release(struct gfx_image_resource *image) {
    if (!image || !image->surface.pixels) return;
    struct gfx_image_resource old=*image;*image=(struct gfx_image_resource){0};old.memory.release(old.context,old.surface.pixels);
}
