#include <ps2_controller.h>
#include <hal/io.h>
enum { WAIT_LIMIT=1000000, DRAIN_LIMIT=64, COMMAND_RETRIES=3 };
static bool initialized;
static uint8_t configuration;
static struct { ps2_receiver receive;void *context; } receivers[2];
static bool port_valid(enum ps2_port p) { return p==PS2_KEYBOARD || p==PS2_MOUSE; }
bool ps2_bind(enum ps2_port p,ps2_receiver receive,void *context) {
    if (!port_valid(p)) return false;
    receivers[p].receive=receive;receivers[p].context=context;return true;
}
static void route(uint8_t status,uint8_t byte) {
    unsigned int p=(status&0x20) ? PS2_MOUSE:PS2_KEYBOARD;
    if (receivers[p].receive) receivers[p].receive(receivers[p].context,byte,(status&0xc0) ? HAL_DEVICE_IO:HAL_DEVICE_OK);
}
static bool wait_input(void) {
    for (unsigned int i=0;i<WAIT_LIMIT;++i) { if (!(inb(0x64)&2)) return true;hal_cpu_relax(); }
    return false;
}
static bool command(uint8_t byte) { if (!wait_input()) return false;outb(0x64,byte);return true; }
static bool data(uint8_t byte) { if (!wait_input()) return false;outb(0x60,byte);return true; }
enum hal_device_error ps2_device_reply(enum ps2_port p,uint8_t *out) {
    if (!port_valid(p) || !out) return HAL_DEVICE_ARGUMENT;
    for (unsigned int i=0;i<WAIT_LIMIT;++i) {
        uint8_t status=inb(0x64);
        if (status&1) {
            uint8_t byte=inb(0x60);
            if (((status&0x20)!=0)!=(p==PS2_MOUSE)) { route(status,byte);continue; }
            if (status&0xc0) return HAL_DEVICE_IO;
            *out=byte;return HAL_DEVICE_OK;
        }
        hal_cpu_relax();
    }
    return HAL_DEVICE_TIMEOUT;
}
static enum hal_device_error set_config(uint8_t config) {
    if (!command(0x60) || !data(config)) return HAL_DEVICE_TIMEOUT;
    configuration=config;return HAL_DEVICE_OK;
}
enum hal_device_error ps2_controller_init(void) {
    if (initialized) return HAL_DEVICE_OK;
    if (inb(0x64)==0xff) return HAL_DEVICE_NO_DEVICE;
    if (!command(0xad) || !command(0xa7)) return HAL_DEVICE_TIMEOUT;
    for (unsigned int i=0;i<DRAIN_LIMIT && (inb(0x64)&1);++i) (void)inb(0x60);
    if (!command(0x20)) return HAL_DEVICE_TIMEOUT;
    uint8_t config;enum hal_device_error e=ps2_device_reply(PS2_KEYBOARD,&config);
    if (e!=HAL_DEVICE_OK) return e;
    e=set_config((config|0x70)&~3u);
    if (e==HAL_DEVICE_OK) initialized=true;
    return e;
}
enum hal_device_error ps2_port_enable(enum ps2_port p,bool irq) {
    if (!port_valid(p)) return HAL_DEVICE_ARGUMENT;
    enum hal_device_error e=ps2_controller_init();if (e!=HAL_DEVICE_OK) return e;
    if (!command(p==PS2_MOUSE ? 0xa8:0xae)) return HAL_DEVICE_TIMEOUT;
    uint8_t config=configuration & ~(p==PS2_MOUSE ? 0x20u:0x10u),bit=p==PS2_MOUSE ? 2:1;
    config=irq ? config|bit:config&~bit;return set_config(config);
}
enum hal_device_error ps2_port_disable(enum ps2_port p) {
    if (!port_valid(p)) return HAL_DEVICE_ARGUMENT;
    if (!initialized) return HAL_DEVICE_NO_DEVICE;
    if (!command(p==PS2_MOUSE ? 0xa7:0xad)) return HAL_DEVICE_TIMEOUT;
    uint8_t config=(configuration | (p==PS2_MOUSE ? 0x20u:0x10u)) & ~(p==PS2_MOUSE ? 2u:1u);
    return set_config(config);
}
enum hal_device_error ps2_aux_probe(void) {
    enum hal_device_error e=ps2_controller_init();if (e!=HAL_DEVICE_OK) return e;
    bool keyboard_on=!(configuration&0x10);
    if (!command(0xad)) return HAL_DEVICE_TIMEOUT;
    ps2_poll(); /* Preserve keys in transit before a non-AUX controller reply. */
    uint8_t reply=0;
    e=command(0xa9) ? ps2_device_reply(PS2_KEYBOARD,&reply):HAL_DEVICE_TIMEOUT;
    if (keyboard_on && !command(0xae)) return HAL_DEVICE_TIMEOUT;
    return e!=HAL_DEVICE_OK ? e:reply==0 ? HAL_DEVICE_OK:HAL_DEVICE_NO_DEVICE;
}
enum hal_device_error ps2_device_command(enum ps2_port p,uint8_t byte) {
    if (!port_valid(p) || !initialized) return HAL_DEVICE_ARGUMENT;
    for (unsigned int attempt=0;attempt<COMMAND_RETRIES;++attempt) {
        if ((p==PS2_MOUSE && !command(0xd4)) || !data(byte)) return HAL_DEVICE_TIMEOUT;
        bool resend=false;
        for (unsigned int i=0;i<16;++i) {
            uint8_t reply;enum hal_device_error e=ps2_device_reply(p,&reply);if (e!=HAL_DEVICE_OK) return e;
            if (reply==0xfa) return HAL_DEVICE_OK;
            if (reply==0xfe) { resend=true;break; }
            if (reply==0xfc || reply==0xfd) return HAL_DEVICE_IO;
            route(p==PS2_MOUSE ? 0x20:0,reply);
        }
        if (!resend) return HAL_DEVICE_TIMEOUT;
    }
    return HAL_DEVICE_TIMEOUT;
}
void ps2_poll(void) {
    for (unsigned int i=0;i<DRAIN_LIMIT;++i) {
        uint8_t status=inb(0x64);if (!(status&1) || status==0xff) break;
        route(status,inb(0x60));
    }
}
