#ifndef NEXUS_PS2_CONTROLLER_H
#define NEXUS_PS2_CONTROLLER_H
#include <hal/device.h>
enum ps2_port { PS2_KEYBOARD, PS2_MOUSE };
typedef void (*ps2_receiver)(void *,uint8_t,enum hal_device_error);
/* Caller masks local IRQs; receivers cannot render, allocate, yield or enable IRQs. */
bool ps2_bind(enum ps2_port,ps2_receiver,void *);
enum hal_device_error ps2_controller_init(void);
enum hal_device_error ps2_port_enable(enum ps2_port,bool irq);
enum hal_device_error ps2_port_disable(enum ps2_port);
enum hal_device_error ps2_aux_probe(void);
enum hal_device_error ps2_device_command(enum ps2_port,uint8_t);
enum hal_device_error ps2_device_reply(enum ps2_port,uint8_t *);
void ps2_poll(void);
#endif
