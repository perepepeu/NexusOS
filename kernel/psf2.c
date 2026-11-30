#include <font.h>
#include <utf8.h>
#include <runtime.h>
bool font_builtin_present(uint32_t);
static uint32_t r32(const uint8_t *p) { return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24); }
enum font_result psf2_open(struct bitmap_font *out,const void *file,size_t bytes) {
    if(!out || !file) return FONT_ARGUMENT;
    *out=(struct bitmap_font){0};
    if(bytes>FONT_FILE_MAX) return FONT_LIMIT;
    if(bytes<32) return FONT_TRUNCATED;
    const uint8_t *p=file;
    if(r32(p)!=0x864ab572 || r32(p+4)!=0 || (r32(p+12)&~1u)) return FONT_FORMAT;
    uint32_t header=r32(p+8),count=r32(p+16),size=r32(p+20),height=r32(p+24),width=r32(p+28);
    if(!count || count>65536 || !height || height>64 || !width || width>32) return FONT_LIMIT;
    uint32_t stride=(width+7)/8;
    if(size!=stride*height || header<32) return FONT_FORMAT;
    if(header>bytes || (uint64_t)count*size>bytes-header) return FONT_TRUNCATED;
    size_t at=header+(size_t)count*size,aliases=0;bool has_sequences=false;
    if(r32(p+12)&1) {
        for(uint32_t glyph=0;glyph<count;++glyph) {
            bool sequence=false,have_scalar=false;
            while(at<bytes && p[at]!=0xff) {
                if(p[at]==0xfe) {
                    has_sequences=true;
                    if(sequence && !have_scalar) return FONT_UNICODE;
                    sequence=true;have_scalar=false;++at;continue;
                }
                uint32_t c;size_t n=utf8_decode((const char *)p+at,bytes-at,&c);
                if(!n || (n==1 && c==0xfffd)) return FONT_UNICODE;
                if(!sequence && ++aliases>FONT_ALIASES_MAX) return FONT_LIMIT;
                have_scalar=true;at+=n;
            }
            if(at==bytes || (sequence && !have_scalar)) return FONT_UNICODE;
            ++at;
        }
    }
    if(at!=bytes) return FONT_FORMAT;
    size_t bitmap_end=header+(size_t)count*size;
    *out=(struct bitmap_font){.file=p,.file_bytes=bytes,.bitmaps=p+header,.width=width,.height=height,.count=count,.glyph_bytes=size,.stride=stride,
        .unicode=(r32(p+12)&1) ? p+bitmap_end:0,.unicode_bytes=bytes-bitmap_end,.alias_count=aliases,.sequences=has_sequences};
    return FONT_OK;
}
static bool greater(struct font_alias a,struct font_alias b) { return a.codepoint>b.codepoint || (a.codepoint==b.codepoint && a.glyph>b.glyph); }
static void down(struct font_alias *a,size_t n,size_t parent) {
    for(;;) {
        size_t child=parent*2+1;if(child>=n)return;
        if(child+1<n && greater(a[child+1],a[child]))++child;
        if(!greater(a[child],a[parent]))return;
        struct font_alias swap=a[parent];a[parent]=a[child];a[child]=swap;parent=child;
    }
}
enum font_result psf2_index(struct bitmap_font *font,struct font_alias *out,size_t capacity) {
    if(!font || font->builtin || (font->alias_count && !out) || capacity<font->alias_count) return FONT_ARGUMENT;
    size_t at=0,used=0;uint32_t glyph=0;bool sequence=false;
    while(at<font->unicode_bytes) {
        uint8_t c=font->unicode[at];
        if(c==0xff) { ++glyph;sequence=false;++at; }
        else if(c==0xfe) { sequence=true;++at; }
        else { uint32_t scalar;size_t n=utf8_decode((const char *)font->unicode+at,font->unicode_bytes-at,&scalar);if(!n)return FONT_UNICODE;
            if(!sequence) { if(used>=capacity)return FONT_ARGUMENT;out[used++]=(struct font_alias){scalar,glyph}; } at+=n; }
    }
    for(size_t i=used/2;i>0;--i)down(out,used,i-1);
    for(size_t i=used;i>1;--i) { struct font_alias swap=out[0];out[0]=out[i-1];out[i-1]=swap;down(out,i-1,0); }
    font->index=out;return FONT_OK;
}
static struct glyph_bitmap glyph(const struct bitmap_font *font,uint32_t id) {
    return (struct glyph_bitmap){font->bitmaps+(size_t)id*font->glyph_bytes,font->width,font->height,font->stride,true};
}
struct glyph_bitmap font_get(const struct bitmap_font *font,uint32_t c) {
    if(!font || font->builtin) return (struct glyph_bitmap){font_bitmap(c),8,16,1,font_builtin_present(c)};
    if(!font->unicode) { if(c<font->count)return glyph(font,c); }
    else if(font->index) {
        size_t lo=0,hi=font->alias_count;
        while(lo<hi) { size_t mid=lo+(hi-lo)/2;if(font->index[mid].codepoint<c)lo=mid+1;else hi=mid; }
        if(lo<font->alias_count && font->index[lo].codepoint==c)return glyph(font,font->index[lo].glyph);
    } else {
        size_t at=0;uint32_t id=0;bool sequence=false;
        while(at<font->unicode_bytes) {
            uint8_t byte=font->unicode[at];
            if(byte==0xff){++id;sequence=false;++at;}
            else if(byte==0xfe){sequence=true;++at;}
            else {uint32_t cp;size_t n=utf8_decode((const char *)font->unicode+at,font->unicode_bytes-at,&cp);if(!n)break;
                if(!sequence && cp==c)return glyph(font,id);
                at+=n;}
        }
    }
    return (struct glyph_bitmap){0,font->width,font->height,font->stride,false};
}
struct glyph_bitmap font_sequence(const struct bitmap_font *font,const char *text,size_t bytes) {
    if(!font || !font->unicode || !font->sequences)return (struct glyph_bitmap){0};
    size_t at=0;uint32_t id=0;
    while(at<font->unicode_bytes) {
        uint8_t byte=font->unicode[at];
        if(byte==0xff){++id;++at;}
        else if(byte==0xfe) {
            size_t start=++at;while(at<font->unicode_bytes && font->unicode[at]!=0xff && font->unicode[at]!=0xfe)++at;
            if(at-start==bytes && !memcmp(font->unicode+start,text,bytes))return glyph(font,id);
        } else ++at;
    }
    return (struct glyph_bitmap){0};
}
