#include <graphics_assets.h>
#include <vfs_internal.h>
#include <ramfs.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static struct ramfs fs;static struct vfs v;static size_t live;static unsigned int allocations,fail_at;static bool fail_read;
void *kmalloc(size_t n) { if (++allocations==fail_at) return NULL;size_t *p=malloc(n+32);assert(p);*p=n;live+=n;return (uint8_t *)p+16; }
void kfree(void *memory) { if (!memory) return;size_t *p=(void *)((uint8_t *)memory-16);assert(live>=*p);live-=*p;free(p); }
enum vfs_error vfs_open(const char *p,unsigned int f,int *fd) { return vfs_core_open(&v,1,p,f,fd); }
enum vfs_error vfs_close(int fd) { return vfs_core_close(&v,1,fd); }
enum vfs_error vfs_seek(int fd,int64_t n,enum vfs_whence w,uint64_t *position) { return vfs_core_seek(&v,1,fd,n,w,position); }
struct vfs_io vfs_read(int fd,void *p,size_t n) { return fail_read ? (struct vfs_io){VFS_IO,0}:vfs_core_read(&v,1,fd,p,n); }
static void put32(uint8_t *p,uint32_t n) { for (unsigned int i=0;i<4;++i) p[i]=(uint8_t)(n>>(8*i)); }
int main(void) {
    uint8_t bmp[58]={0};bmp[0]='B';bmp[1]='M';put32(bmp+2,sizeof bmp);put32(bmp+10,54);put32(bmp+14,40);put32(bmp+18,1);put32(bmp+22,1);bmp[26]=1;bmp[28]=24;bmp[54]=0x33;bmp[55]=0x22;bmp[56]=0x11;bmp[57]=0xee;
    uint8_t psf[50]={0};put32(psf,0x864ab572);put32(psf+8,32);put32(psf+12,1);put32(psf+16,1);put32(psf+20,16);put32(psf+24,16);put32(psf+28,8);memset(psf+32,0x80,16);psf[48]='A';psf[49]=0xff;
    ramfs_init(&fs);assert(ramfs_import_file(&fs,"IMAGE.BMP",bmp,sizeof bmp)==VFS_OK);
    assert(ramfs_import_file(&fs,"FONT.PSF",psf,sizeof psf)==VFS_OK);assert(ramfs_import_file(&fs,"BAD",psf,4)==VFS_OK);
    assert(vfs_core_init(&v,&fs.volume)==VFS_OK);char cwd[VFS_PATH_MAX];assert(vfs_core_getcwd(&v,1,cwd,sizeof cwd)==VFS_OK);
    struct gfx_image_resource image={0};struct gfx_font_resource font={0};
    for (unsigned int round=0;round<30;++round) {
        assert(gfx_image_load_vfs(&image,"/IMAGE.BMP")==GFX_ASSET_OK);uint32_t color;assert(gfx_get_pixel(&image.surface,0,0,&color) && color==0xff112233);
        gfx_image_release(&image);assert(!live);
        assert(gfx_font_load_vfs(&font,"/FONT.PSF")==GFX_ASSET_OK && font_get(&font.font,'A').present);gfx_font_release(&font);assert(!live);
        assert(gfx_image_load_vfs(&image,"/BAD")==GFX_ASSET_TRUNCATED && !live);
        assert(gfx_font_load_vfs(&font,"/BAD")==GFX_ASSET_TRUNCATED && !live);
    }
    assert(gfx_image_load_vfs(&image,"/missing")==GFX_ASSET_IO && !live);
    assert(gfx_image_load_vfs(&image,"/")==GFX_ASSET_IO && !live);
    fail_read=true;assert(gfx_image_load_vfs(&image,"/IMAGE.BMP")==GFX_ASSET_IO && !live);fail_read=false;
    for (unsigned int fail=1;fail<=2;++fail) { allocations=0;fail_at=fail;assert(gfx_font_load_vfs(&font,"/FONT.PSF")==GFX_ASSET_MEMORY && !live); }fail_at=0;
    struct vfs_stats stats;vfs_core_stats(&v,&stats);assert(stats.descriptors==0);
    char after[VFS_PATH_MAX];assert(vfs_core_getcwd(&v,1,after,sizeof after)==VFS_OK && !strcmp(cwd,after));
    puts("OK: native VFS asset adapters over real VFS/RAMFS, repeated font/BMP loads, short/invalid files, directories/read errors, OOM, no leaked FDs/allocations or cwd changes.");
}
