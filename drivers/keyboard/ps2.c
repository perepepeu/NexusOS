#include <ps2.h>
#include <hal/io.h>
enum { PS2_WAIT_LIMIT=1000000 };
static enum hal_device_error protocol_error;
static bool wait_input(void) {
    for (unsigned int i = 0; i < PS2_WAIT_LIMIT; ++i) {
        if (!(inb(0x64) & 2)) return true;
        hal_cpu_relax();
    }
    return false;
}
static bool command(uint8_t value) {
    if (!wait_input()) return false;
    outb(0x64, value);
    return true;
}
static bool data(uint8_t value) {
    if (!wait_input()) return false;
    outb(0x60, value);
    return true;
}
static bool receive(uint8_t *value) {
    for (unsigned int i = 0; i < PS2_WAIT_LIMIT; ++i) {
        uint8_t status = inb(0x64);
        if (status & 1) {
            uint8_t byte = inb(0x60);
            if (status & 0xc0) { protocol_error=HAL_DEVICE_IO;return false; }
            if (status & 0x20) continue;
            *value = byte;
            return true;
        }
        hal_cpu_relax();
    }
    return false;
}
static bool device_command(uint8_t value) {
    for (unsigned int attempt = 0; attempt < 3; ++attempt) {
        if (!data(value)) return false;
        for (unsigned int i = 0; i < 16; ++i) {
            uint8_t reply;
            if (!receive(&reply)) return false;
            if (reply == 0xfa) return true;
            if (reply == 0xfe) break;
            if (reply == 0xfc || reply == 0xfd) { protocol_error=HAL_DEVICE_IO;return false; }
            /* Descarta teclas que ja estavam em transito antes do ACK. */
        }
    }
    return false;
}

enum hal_device_error ps2_keyboard_start(void) {
    protocol_error=HAL_DEVICE_TIMEOUT;
    if(inb(0x64)==0xff)return HAL_DEVICE_NO_DEVICE;
    uint8_t config=0;
    bool ok=command(0xad) && command(0xa7);
    for(unsigned int i=0;i<64 && (inb(0x64)&1);++i)(void)inb(0x60);
    ok=ok && command(0x20) && receive(&config);
    config=(config|0x40)&~0x03;
    ok=ok && command(0x60) && data(config) && command(0xae)
        && device_command(0xf5) && device_command(0xf0) && device_command(0x02) && device_command(0xf4);
    config=(config|1)&~0x10;
    ok=ok && command(0x60) && data(config);
    return ok ? HAL_DEVICE_OK:protocol_error;
}
enum hal_device_error ps2_keyboard_read(uint8_t *out) {
    if(!out)return HAL_DEVICE_ARGUMENT;
    uint8_t status=inb(0x64);
    if(!(status&1))return HAL_DEVICE_BUSY;
    uint8_t byte=inb(0x60);
    if(status&0x20)return HAL_DEVICE_UNSUPPORTED;
    if(status&0xc0)return HAL_DEVICE_IO;
    *out=byte;return HAL_DEVICE_OK;
}
