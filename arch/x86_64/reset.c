#include <hal/machine_io.h>
static void event(const struct hal_machine_io *io,enum hal_machine_event value) {
    if(io->notify)io->notify(io->context,value);
}
enum hal_device_error hal_machine_reboot(const struct hal_machine_reset *reset,const struct hal_machine_io *io) {
    if(!reset || !io || !io->in8 || !io->out8 || !io->wait || !io->drain)return HAL_DEVICE_ARGUMENT;
    event(io,HAL_MACHINE_REBOOT_REQUEST);io->drain(io->context);
    if(reset->port) {
        event(io,HAL_MACHINE_RESET_FIRMWARE);io->drain(io->context);
        io->out8(io->context,reset->port,reset->value);io->wait(io->context,10);
    }
    event(io,HAL_MACHINE_RESET_FALLBACK);io->drain(io->context);
    for(unsigned int i=0;i<1000000;++i)if(!(io->in8(io->context,0x64)&2)) {
        io->out8(io->context,0x64,0xfe);io->wait(io->context,10);
        event(io,HAL_MACHINE_REBOOT_FAILED);return HAL_DEVICE_IO;
    }
    event(io,HAL_MACHINE_REBOOT_FAILED);return HAL_DEVICE_TIMEOUT;
}
