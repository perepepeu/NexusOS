#include <io.h>
#include <serial.h>

static hal_device_id device;
enum hal_device_error serial_driver_init(void) {
    uint64_t flags=irq_save();
    if(!device)device=hal_device_register("serial0",HAL_DEVICE_SERIAL,HAL_DEVICE_PLATFORM);
    if(!device) { irq_restore(flags);return HAL_DEVICE_NO_SPACE; }
    (void)hal_device_set_state(device,HAL_DEVICE_INITIALIZING,HAL_DEVICE_OK);
    outb(0x3f9, 0x00);
    outb(0x3fb, 0x80);
    outb(0x3f8, 0x01);  /* COM1, 115200 baud, 8N1, polling. */
    outb(0x3f9, 0x00);
    outb(0x3fb, 0x03);
    outb(0x3fa, 0xc7);
    outb(0x3fc, 0x0b);
    enum hal_device_error error=inb(0x3fd)==0xff ? HAL_DEVICE_NO_DEVICE:HAL_DEVICE_OK;
    (void)hal_device_set_state(device,error ? HAL_DEVICE_UNAVAILABLE:HAL_DEVICE_READY,error);
    irq_restore(flags);
    return error;
}
void serial_init(void) { (void)serial_driver_init(); }

static bool uart_putc(char character) {
    for (unsigned int retries = 0; retries < 100000; ++retries) {
        if (inb(0x3fd) & 0x20) {
            outb(0x3f8, (uint8_t)character);
            return true;
        }
    }
    return false;
}
enum hal_device_error serial_write_checked(const char *message,size_t bytes,size_t *completed) {
    if(!completed || (!message && bytes))return HAL_DEVICE_ARGUMENT;
    *completed=0;
    if(!bytes)return HAL_DEVICE_OK;
    struct hal_device_info info;
    if(!hal_device_info(device,&info) || info.state!=HAL_DEVICE_READY)return HAL_DEVICE_NO_DEVICE;
    uint64_t flags=irq_save();
    while(*completed<bytes) {
        char c=message[*completed];
        if((c=='\n' && !uart_putc('\r')) || !uart_putc(c))break;
        ++*completed;
    }
    irq_restore(flags);return *completed==bytes ? HAL_DEVICE_OK:HAL_DEVICE_TIMEOUT;
}

void serial_write(const char *message) {
    uint64_t flags = irq_save();
    while (*message) {
        if (*message == '\n') uart_putc('\r');
        uart_putc(*message++);
    }
    irq_restore(flags);
}
void serial_write_n(const char *message, size_t bytes) {
    uint64_t flags = irq_save();
    for (size_t i = 0; i < bytes; ++i) {
        if (message[i] == '\n') uart_putc('\r');
        uart_putc(message[i]);
    }
    irq_restore(flags);
}
