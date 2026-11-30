#include <graphics_assets.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct env { size_t live,peak;unsigned int allocations,fail_at,opens,closes;const uint8_t *file;size_t bytes,offset;bool read_fail,close_fail,short_file,growing; };
static void *allocate(void *context,size_t n) { struct env *e=context;if (++e->allocations==e->fail_at) return NULL;uint8_t *p=malloc(n+32);assert(p);memcpy(p,&n,sizeof n);p[15]=0xa5;p[16+n]=0xa5;e->live+=n;if (e->live>e->peak) e->peak=e->live;return p+16; }
static void release(void *context,void *data) { struct env *e=context;uint8_t *p=(uint8_t *)data-16;size_t n;memcpy(&n,p,sizeof n);assert(p[15]==0xa5 && p[16+n]==0xa5 && e->live>=n);e->live-=n;free(p); }
static const struct gfx_asset_memory memory={allocate,release};
static bool open_file(void *ctx,const char *path,uint64_t *h,size_t *n) { struct env *e=ctx;(void)path;++e->opens;e->offset=0;*n=e->bytes;*h=7;return true; }
static bool read_file(void *ctx,uint64_t h,void *out,size_t n,size_t *done) { struct env *e=ctx;assert(h==7);if (e->read_fail) return false;
    if (e->offset==e->bytes) { *done=e->growing ? 1:0;return true; }
    if (e->short_file && e->offset>=e->bytes/2) { *done=0;return true; }
    size_t count=e->bytes-e->offset;if (count>n) count=n;if (count>3) count=3;memcpy(out,e->file+e->offset,count);e->offset+=count;*done=count;return true;
}
static bool close_file(void *ctx,uint64_t h) { struct env *e=ctx;assert(h==7);++e->closes;return !e->close_fail; }
static const struct gfx_asset_files files={open_file,read_file,close_file};
static void put32(uint8_t *p,uint32_t n) { for (unsigned int i=0;i<4;++i) p[i]=(uint8_t)(n>>(8*i)); }
static void bmp(uint8_t out[70],bool top,bool wide) {
    memset(out,0,70);out[0]='B';out[1]='M';put32(out+2,70);put32(out+10,54);put32(out+14,40);put32(out+18,2);put32(out+22,top ? (uint32_t)-2:2);out[26]=1;out[28]=wide ? 32:24;
    const uint8_t rows[2][8]={{0,0,255,0,255,0,0xcc,0xcc},{255,0,0,255,255,255,0xcc,0xcc}};
    for (int y=0;y<2;++y) { uint8_t *p=out+54+(top ? y:1-y)*8;
        if (!wide) memcpy(p,rows[y],8);else for (int x=0;x<2;++x) { memcpy(p+x*4,rows[y]+x*3,3);p[x*4+3]=(uint8_t)(x*127); }
    }
}
int main(void) {
    struct env e={0};struct gfx_image_resource image={0};uint8_t data[70];
    const uint32_t colors[]={0xffff0000,0xff00ff00,0xff0000ff,0xffffffff};
    for (int top=0;top<2;++top) for (int wide=0;wide<2;++wide) {
        bmp(data,top,wide);assert(gfx_image_open_memory(&image,data,sizeof data,&memory,&e)==GFX_ASSET_OK);
        for (int y=0;y<2;++y) for (int x=0;x<2;++x) { uint32_t c;assert(gfx_get_pixel(&image.surface,x,y,&c) && c==colors[y*2+x]); }
        gfx_image_release(&image);gfx_image_release(&image);assert(!e.live);
    }
    bmp(data,false,false);uint8_t mutated[70];struct gfx_bmp_view view;
    for (size_t n=0;n<70;++n) { memcpy(mutated,data,70);put32(mutated+2,(uint32_t)n);assert(gfx_bmp_open(&view,mutated,n)!=GFX_ASSET_OK); }
    memcpy(mutated,data,70);put32(mutated+18,UINT32_MAX);assert(gfx_bmp_open(&view,mutated,70)!=GFX_ASSET_OK);
    memcpy(mutated,data,70);put32(mutated+22,0x80000000);assert(gfx_bmp_open(&view,mutated,70)==GFX_ASSET_LIMIT);
    memcpy(mutated,data,70);put32(mutated+30,3);assert(gfx_bmp_open(&view,mutated,70)==GFX_ASSET_UNSUPPORTED);
    memcpy(mutated,data,70);put32(mutated+10,UINT32_MAX);assert(gfx_bmp_open(&view,mutated,70)==GFX_ASSET_TRUNCATED);
    memcpy(mutated,data,70);put32(mutated+14,124);assert(gfx_bmp_open(&view,mutated,70)==GFX_ASSET_UNSUPPORTED);
    assert(gfx_bmp_open(&view,(void *)(UINTPTR_MAX-4),70)==GFX_ASSET_ARGUMENT);
    uint32_t random=123;for (unsigned int i=0;i<2000;++i) { memcpy(mutated,data,70);random=random*1664525+1013904223;mutated[random%70]^=(uint8_t)(1u<<(i%8));
        enum gfx_asset_result r=gfx_image_open_memory(&image,mutated,70,&memory,&e);if (r==GFX_ASSET_OK) gfx_image_release(&image);assert(!e.live);
    }
    e.file=data;e.bytes=70;
    assert(gfx_image_load(&image,"/test.bmp",&memory,&files,&e)==GFX_ASSET_OK);assert(e.opens==e.closes);gfx_image_release(&image);assert(!e.live);
    for (unsigned int kind=0;kind<4;++kind) {
        e.read_fail=kind==0;e.close_fail=kind==1;e.short_file=kind==2;e.growing=kind==3;
        assert(gfx_image_load(&image,"/test.bmp",&memory,&files,&e)==GFX_ASSET_IO && !image.surface.pixels && !e.live && e.opens==e.closes);
    }
    e.read_fail=e.close_fail=e.short_file=e.growing=false;
    for (unsigned int fail=1;fail<=2;++fail) { e.allocations=0;e.fail_at=fail;assert(gfx_image_load(&image,"/test.bmp",&memory,&files,&e)==GFX_ASSET_MEMORY && !e.live && e.opens==e.closes); }e.fail_at=0;
    uint8_t psf[51]={0};put32(psf,0x864ab572);put32(psf+8,32);put32(psf+12,1);put32(psf+16,1);put32(psf+20,16);put32(psf+24,16);put32(psf+28,8);memset(psf+32,0x80,16);psf[48]='A';psf[49]=0xff;
    struct gfx_font_resource font={0};assert(gfx_font_open_memory(&font,psf,50,&memory,&e)==GFX_ASSET_OK);
    assert(font.font.index && font.font.file!=psf && font_get(&font.font,'A').present);psf[32]=0;assert(font_get(&font.font,'A').bytes[0]==0x80);
    gfx_font_release(&font);gfx_font_release(&font);assert(!e.live);
    for (size_t n=0;n<50;++n) assert(gfx_font_open_memory(&font,psf,n,&memory,&e)!=GFX_ASSET_OK && !e.live);
    for (unsigned int fail=1;fail<=2;++fail) { e.allocations=0;e.fail_at=fail;assert(gfx_font_open_memory(&font,psf,50,&memory,&e)==GFX_ASSET_MEMORY && !e.live); }e.fail_at=0;
    e.file=psf;e.bytes=50;assert(gfx_font_load(&font,"/font.psf",&memory,&files,&e)==GFX_ASSET_OK);gfx_font_release(&font);assert(!e.live && e.opens==e.closes);
    puts("OK: exact 24/32-bit BMP pixels/orientations/padding, malformed/truncated/overflow images, PSF ownership/indexing, bounded streams, OOM and resource/descriptor cleanup.");
}
