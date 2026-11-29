#ifndef NEXUS_PS2_H
#define NEXUS_PS2_H
#include <hal/device.h>
/* Physical controller only; caller masks IRQ1 during start. */
enum hal_device_error ps2_keyboard_start(void);
/* BUSY: no byte, UNSUPPORTED: auxiliary byte consumed, IO: bad byte consumed. */
enum hal_device_error ps2_keyboard_read(uint8_t *);
#endif
