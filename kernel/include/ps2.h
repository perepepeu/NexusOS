#ifndef NEXUS_PS2_H
#define NEXUS_PS2_H
#include <hal/device.h>
/* Keyboard protocol; shared physical transport is ps2_controller.h. */
enum hal_device_error ps2_keyboard_start(void);
#endif
