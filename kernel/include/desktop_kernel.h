#ifndef NEXUS_DESKTOP_KERNEL_H
#define NEXUS_DESKTOP_KERNEL_H
struct video_mode;
/* Creates a separate desktop task and waits; no default-boot policy here. */
void desktop_run(const struct video_mode *);
#endif
