#include <graphics_resources.h>
#include <graphics_assets.h>
#include <graphics_present_kernel.h>
#include <video.h>
#include <renderer.h>
#include <console.h>
#include <pmm.h>
#include <heap.h>
#include <vmm.h>
#include <process_resources.h>
#include <runtime.h>
#include <vfs.h>
#include <panic.h>
#include <log.h>
static void put32(uint8_t *p,uint32_t n) { for (unsigned int i=0;i<4;++i) p[i]=(uint8_t)(n>>(8*i)); }
static void file(const char *path,const void *data,size_t bytes) {
    int fd;KASSERT(vfs_open(path,VFS_WRITE|VFS_CREATE|VFS_EXCLUSIVE,&fd)==VFS_OK);
    struct vfs_io result=vfs_write(fd,data,bytes);KASSERT(result.error==VFS_OK && result.count==bytes && vfs_close(fd)==VFS_OK);
}
static uint32_t pixel(const struct gfx_surface *s,int x,int y) { uint32_t out;KASSERT(gfx_get_pixel(s,x,y,&out));return out; }
static uint32_t render(struct gfx_present_kernel *k,const struct gfx_surface *display,const struct gfx_font_resource *font,const struct gfx_image_resource *image,enum locale_id locale) {
    struct gfx_frame frame;KASSERT(gfx_frame_begin(&k->presenter,&frame)==GFX_PRESENT_OK);
    KASSERT(gfx_frame_region(&frame,(struct gfx_rect){0,0,160,160}));KASSERT(gfx_clear(&frame.canvas,0xff101216));
    struct gfx_text_options text=gfx_text_defaults();text.horizontal=GFX_TEXT_CENTER;
    const char *heading=gfx_ui_label(GFX_UI_RESOURCES,locale);KASSERT(gfx_text_draw(&frame.canvas,(struct gfx_rect){4,4,152,20},gfx_ui_font(),&text,heading,strlen(heading),NULL));
    const char *ok=gfx_ui_label(GFX_UI_OK,locale),*cancel=gfx_ui_label(GFX_UI_CANCEL,locale);
    KASSERT(gfx_control_draw(&frame.canvas,GFX_CONTROL_BUTTON,(struct gfx_rect){4,28,64,28},GFX_CONTROL_FOCUSED,gfx_ui_font(),ok,strlen(ok)));
    KASSERT(gfx_control_draw(&frame.canvas,GFX_CONTROL_BUTTON,(struct gfx_rect){72,28,84,28},GFX_CONTROL_HOVER,gfx_ui_font(),cancel,strlen(cancel)));
    text.horizontal=GFX_TEXT_LEFT;
    KASSERT(gfx_text_draw(&frame.canvas,(struct gfx_rect){4,64,8,18},gfx_ui_font(),&text,"é",2,NULL));
    KASSERT(gfx_text_draw(&frame.canvas,(struct gfx_rect){16,64,8,18},gfx_ui_font(),&text,"e\xcc\x81",3,NULL));
    for (int y=0;y<18;++y) for (int x=0;x<8;++x) KASSERT(pixel(&frame.canvas.surface,4+x,64+y)==pixel(&frame.canvas.surface,16+x,64+y));
    KASSERT(gfx_text_draw(&frame.canvas,(struct gfx_rect){108,64,8,18},&font->font,&text,"A",1,NULL));
    KASSERT(pixel(&frame.canvas.surface,108,64)==0xffe8ebef && pixel(&frame.canvas.surface,109,64)==0xff101216);
    KASSERT(gfx_blit(&frame.canvas,124,64,&image->surface,(struct gfx_rect){0,0,2,2},GFX_COPY));
    KASSERT(pixel(&frame.canvas.surface,124,64)==0xffff0000 && pixel(&frame.canvas.surface,125,64)==0xff00ff00);
    KASSERT(pixel(&frame.canvas.surface,124,65)==0xff0000ff && pixel(&frame.canvas.surface,125,65)==0xffffffff);
    for (unsigned int i=0;i<6;++i) KASSERT(gfx_icon_draw(&frame.canvas,(enum gfx_icon)i,(int32_t)(4+i*24),88,0xff80b8d9));
    KASSERT(gfx_control_draw(&frame.canvas,GFX_CONTROL_CHECKBOX,(struct gfx_rect){4,118,16,16},GFX_CONTROL_CHECKED,gfx_ui_font(),NULL,0));
    KASSERT(gfx_control_draw(&frame.canvas,GFX_CONTROL_RADIO,(struct gfx_rect){28,118,16,16},GFX_CONTROL_CHECKED,gfx_ui_font(),NULL,0));
    KASSERT(gfx_control_draw(&frame.canvas,GFX_CONTROL_TOGGLE,(struct gfx_rect){52,116,32,20},GFX_CONTROL_CHECKED,gfx_ui_font(),NULL,0));
    text.wrap=GFX_TEXT_WRAP_WORD;const char *loading=gfx_ui_label(GFX_UI_LOADING,locale);
    KASSERT(gfx_text_draw(&frame.canvas,(struct gfx_rect){4,140,152,20},gfx_ui_font(),&text,loading,strlen(loading),NULL));
    KASSERT(gfx_frame_end(&frame)==GFX_PRESENT_OK);uint64_t wait=0;enum gfx_present_result result=gfx_present(&k->presenter,&wait);
    if (result==GFX_PRESENT_DEFERRED) { KASSERT(gfx_present_kernel_wait(k)==GFX_PRESENT_OK);result=gfx_present(&k->presenter,&wait); }
    KASSERT(result==GFX_PRESENT_OK);
    uint32_t hash=2166136261u;for (int y=0;y<160;++y) for (int x=0;x<160;++x) { hash^=pixel(display,x,y);hash*=16777619; }
    return hash;
}
void graphics_resources_selftest(const struct video_mode *mode) {
    KASSERT(mode && mode->surface.width>=160 && mode->surface.height>=160);
    struct pmm_stats before,after;pmm_get_stats(&before);struct heap_stats hb,ha;heap_get_stats(&hb);
    struct vfs_stats vb,va;vfs_get_stats(&vb);size_t resources=process_resource_count(process_current_pid());
    const struct bitmap_font *console_before=console_font();struct text_style style_before=console_style();enum locale_id locale_before=i18n_locale();
    char cwd_before[VFS_PATH_MAX],cwd_after[VFS_PATH_MAX];KASSERT(vfs_getcwd(cwd_before,sizeof cwd_before)==VFS_OK);
    uint8_t bmp[70]={0};bmp[0]='B';bmp[1]='M';put32(bmp+2,sizeof bmp);put32(bmp+10,54);put32(bmp+14,40);put32(bmp+18,2);put32(bmp+22,2);bmp[26]=1;bmp[28]=24;
    const uint8_t bottom[]={255,0,0,255,255,255,0xee,0xee},top[]={0,0,255,0,255,0,0xee,0xee};memcpy(bmp+54,bottom,8);memcpy(bmp+62,top,8);
    uint8_t psf[50]={0};put32(psf,0x864ab572);put32(psf+8,32);put32(psf+12,1);put32(psf+16,1);put32(psf+20,16);put32(psf+24,16);put32(psf+28,8);memset(psf+32,0x80,16);psf[48]='A';psf[49]=0xff;
    file("/tmp/gfx.bmp",bmp,sizeof bmp);file("/tmp/gfx.psf",psf,sizeof psf);file("/tmp/gfx.bad","bad!",4);
    struct gfx_image_resource image={0};struct gfx_font_resource font={0};
    KASSERT(gfx_image_load_vfs(&image,"/tmp/gfx.bad")==GFX_ASSET_TRUNCATED);
    KASSERT(gfx_font_load_vfs(&font,"/tmp/gfx.bad")==GFX_ASSET_TRUNCATED);
    KASSERT(gfx_image_load_vfs(&image,"/tmp/gfx.missing")==GFX_ASSET_IO);
    KASSERT(gfx_image_load_vfs(&image,"/tmp/gfx.bmp")==GFX_ASSET_OK && gfx_font_load_vfs(&font,"/tmp/gfx.psf")==GFX_ASSET_OK);
    struct gfx_surface display;KASSERT(gfx_surface_from_text(&display,&mode->surface));display.width=display.height=160;
    uint8_t *saved=process_map_pages(25,VMM_WRITE);KASSERT(saved);for (size_t y=0;y<160;++y) memcpy(saved+y*640,display.pixels+y*display.pitch,640);
    struct gfx_present_kernel k={0};KASSERT(gfx_present_kernel_init(&k,&display,30)==GFX_PRESENT_OK);
    uint32_t pt=render(&k,&display,&font,&image,LOCALE_PT_BR),en=render(&k,&display,&font,&image,LOCALE_EN_US);KASSERT(pt!=en);
    KASSERT(gfx_present_kernel_destroy(&k)==GFX_PRESENT_OK);
    for (size_t y=0;y<160;++y) { memcpy(display.pixels+y*display.pitch,saved+y*640,640);KASSERT(!memcmp(display.pixels+y*display.pitch,saved+y*640,640)); }
    KASSERT(process_resource_release(saved));gfx_font_release(&font);gfx_image_release(&image);
    KASSERT(vfs_remove("/tmp/gfx.bmp",false)==VFS_OK && vfs_remove("/tmp/gfx.psf",false)==VFS_OK && vfs_remove("/tmp/gfx.bad",false)==VFS_OK);
    KASSERT(vfs_getcwd(cwd_after,sizeof cwd_after)==VFS_OK && !strcmp(cwd_before,cwd_after));struct text_style style_after=console_style();
    KASSERT(console_font()==console_before && !memcmp(&style_before,&style_after,sizeof style_before) && i18n_locale()==locale_before);
    pmm_get_stats(&after);heap_get_stats(&ha);vfs_get_stats(&va);
    KASSERT(before.allocated_pages==after.allocated_pages && before.free_pages==after.free_pages && hb.requested_bytes==ha.requested_bytes && hb.mapped_bytes==ha.mapped_bytes);
    KASSERT(vb.descriptors==va.descriptors && vb.mounts==va.mounts && resources==process_resource_count(process_current_pid()));
    log_info("test","Graphics resources: pt-BR hash=%u en-US hash=%u; text/PSF/BMP/VFS/icons/controls/invalid inputs OK.",pt,en);
    log_info("test","Graphics resources: PMM=%llu->%llu heap=%llu->%llu fds=%u->%u; console/cwd/locale/framebuffer preserved.",
        (unsigned long long)before.allocated_pages,(unsigned long long)after.allocated_pages,(unsigned long long)hb.requested_bytes,(unsigned long long)ha.requested_bytes,vb.descriptors,va.descriptors);
}
