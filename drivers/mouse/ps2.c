#include <ps2_mouse.h>
#include <ps2_controller.h>
static enum hal_device_error sample_rate(uint8_t rate) {
    enum hal_device_error e=ps2_device_command(PS2_MOUSE,0xf3);
    return e==HAL_DEVICE_OK ? ps2_device_command(PS2_MOUSE,rate):e;
}
enum hal_device_error ps2_mouse_start(uint8_t *out) {
    if (!out) return HAL_DEVICE_ARGUMENT;
    enum hal_device_error e=ps2_aux_probe();
    if (e==HAL_DEVICE_OK) e=ps2_port_enable(PS2_MOUSE,false);
    if (e==HAL_DEVICE_OK) { e=ps2_device_command(PS2_MOUSE,0xf5);if (e==HAL_DEVICE_TIMEOUT) e=HAL_DEVICE_NO_DEVICE; }
    if (e==HAL_DEVICE_OK) e=ps2_device_command(PS2_MOUSE,0xff);
    uint8_t reply=0,id=0;
    if (e==HAL_DEVICE_OK) e=ps2_device_reply(PS2_MOUSE,&reply);
    if (e==HAL_DEVICE_OK && reply!=0xaa) e=HAL_DEVICE_BAD_DATA;
    if (e==HAL_DEVICE_OK) e=ps2_device_reply(PS2_MOUSE,&id);
    if (e==HAL_DEVICE_OK && id!=0 && id!=3 && id!=4) e=HAL_DEVICE_UNSUPPORTED;
    if (e==HAL_DEVICE_OK) e=ps2_device_command(PS2_MOUSE,0xf6);
    /* IntelliMouse negotiation: standard devices keep ID 0 and 3-byte packets. */
    const uint8_t rates[]={200,100,80};
    for (unsigned int i=0;e==HAL_DEVICE_OK && i<sizeof rates;++i) e=sample_rate(rates[i]);
    if (e==HAL_DEVICE_OK) e=ps2_device_command(PS2_MOUSE,0xf2);
    if (e==HAL_DEVICE_OK) e=ps2_device_reply(PS2_MOUSE,&id);
    if (e==HAL_DEVICE_OK && id!=0 && id!=3 && id!=4) e=HAL_DEVICE_UNSUPPORTED;
    if (e==HAL_DEVICE_OK) e=sample_rate(80);
    if (e==HAL_DEVICE_OK) e=ps2_device_command(PS2_MOUSE,0xe6);
    if (e==HAL_DEVICE_OK) e=ps2_device_command(PS2_MOUSE,0xea);
    if (e==HAL_DEVICE_OK) e=ps2_device_command(PS2_MOUSE,0xf4);
    if (e==HAL_DEVICE_OK) e=ps2_port_enable(PS2_MOUSE,true);
    if (e!=HAL_DEVICE_OK) (void)ps2_port_disable(PS2_MOUSE);
    else *out=id;
    return e;
}
