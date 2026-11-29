#include <framebuffer.h>
static hal_device_id device;
enum hal_device_error framebuffer_select(const struct boot_video *boot,size_t min_width,size_t min_height,struct video_mode *out) {
    if(!out || !min_width || !min_height)return HAL_DEVICE_ARGUMENT;
    if(!boot || !boot->items || !boot->count)return HAL_DEVICE_NO_DEVICE;
    for(uint64_t i=0;i<boot->count && i<BOOT_MAX_FRAMEBUFFERS;++i) {
        const struct boot_framebuffer *f=&boot->items[i];
        if(f->memory_model!=BOOT_FRAMEBUFFER_RGB || !f->pitch || f->height>SIZE_MAX/f->pitch)continue;
        struct video_mode mode={.surface={(uint8_t *)f->address,f->pitch*f->height,f->width,f->height,f->pitch,
            f->red_mask_size,f->red_mask_shift,f->green_mask_size,f->green_mask_shift,f->blue_mask_size,f->blue_mask_shift},.bpp=f->bpp};
        if(f->width>=min_width && f->height>=min_height && video_mode_valid(&mode)) { *out=mode;return HAL_DEVICE_OK; }
    }
    return HAL_DEVICE_UNSUPPORTED;
}
enum hal_device_error framebuffer_driver_init(const struct boot_video *boot,size_t w,size_t h,struct video_mode *out) {
    if(!device)device=hal_device_register("video0",HAL_DEVICE_VIDEO,HAL_DEVICE_PLATFORM);
    if(!device)return HAL_DEVICE_NO_SPACE;
    (void)hal_device_set_state(device,HAL_DEVICE_INITIALIZING,HAL_DEVICE_OK);
    enum hal_device_error e=framebuffer_select(boot,w,h,out);
    (void)hal_device_set_state(device,e==HAL_DEVICE_OK ? HAL_DEVICE_READY:e==HAL_DEVICE_ARGUMENT ? HAL_DEVICE_FAILED:HAL_DEVICE_UNAVAILABLE,e);
    return e;
}
