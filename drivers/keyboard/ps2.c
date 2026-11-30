#include <ps2.h>
#include <ps2_controller.h>
enum hal_device_error ps2_keyboard_start(void) {
    enum hal_device_error e=ps2_port_enable(PS2_KEYBOARD,false);
    const uint8_t sequence[]={0xf5,0xf0,0x02,0xf4};
    for (unsigned int i=0;e==HAL_DEVICE_OK && i<sizeof sequence;++i) e=ps2_device_command(PS2_KEYBOARD,sequence[i]);
    if (e==HAL_DEVICE_OK) e=ps2_port_enable(PS2_KEYBOARD,true);
    if (e!=HAL_DEVICE_OK) (void)ps2_port_disable(PS2_KEYBOARD);
    return e;
}
