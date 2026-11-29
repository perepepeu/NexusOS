#ifndef NEXUS_FRAMEBUFFER_H
#define NEXUS_FRAMEBUFFER_H
#include <boot_info.h>
#include <video.h>
#include <hal/device.h>
enum hal_device_error framebuffer_select(const struct boot_video *,size_t min_width,size_t min_height,struct video_mode *);
enum hal_device_error framebuffer_driver_init(const struct boot_video *,size_t min_width,size_t min_height,struct video_mode *);
#endif
