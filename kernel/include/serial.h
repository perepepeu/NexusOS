#ifndef NEXUS_SERIAL_H
#define NEXUS_SERIAL_H
#include <stddef.h>
#include <hal/device.h>
enum hal_device_error serial_driver_init(void);
void serial_init(void);
void serial_write(const char *message);
void serial_write_n(const char *message, size_t bytes);
/* Checked transfer counts source bytes; legacy logging remains best effort. */
enum hal_device_error serial_write_checked(const char *,size_t,size_t *completed);
#endif
