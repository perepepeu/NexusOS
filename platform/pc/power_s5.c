#include <platform/power.h>
static void event(const struct hal_machine_io *io,enum hal_machine_event value) {
    if(io && io->notify)io->notify(io->context,value);
}
enum hal_device_error platform_power_s5(const struct platform_acpi_power *acpi,const struct hal_machine_io *io) {
    if(!acpi)return HAL_DEVICE_ARGUMENT;
    if(!acpi->sleep_supported) { event(io,HAL_MACHINE_SHUTDOWN_UNSUPPORTED);return HAL_DEVICE_UNSUPPORTED; }
    if(!acpi->pm1a || acpi->sleep_a>7 || acpi->sleep_b>7)return HAL_DEVICE_BAD_DATA;
    if(!io || !io->in16 || !io->out8 || !io->out16 || !io->wait || !io->drain)return HAL_DEVICE_ARGUMENT;
    if(!(io->in16(io->context,acpi->pm1a)&1)) {
        if(!acpi->smi_port || !acpi->acpi_enable) { event(io,HAL_MACHINE_SHUTDOWN_UNSUPPORTED);return HAL_DEVICE_UNSUPPORTED; }
        io->out8(io->context,acpi->smi_port,acpi->acpi_enable);
        unsigned int i;
        for(i=0;i<100 && !(io->in16(io->context,acpi->pm1a)&1);++i)io->wait(io->context,1);
        if(i==100) { event(io,HAL_MACHINE_ENABLE_TIMEOUT);return HAL_DEVICE_TIMEOUT; }
    }
    event(io,HAL_MACHINE_SHUTDOWN_REQUEST);io->drain(io->context);
    io->out16(io->context,acpi->pm1a,(io->in16(io->context,acpi->pm1a)&~0x3c00u)|((uint16_t)acpi->sleep_a<<10)|(1u<<13));
    if(acpi->pm1b)io->out16(io->context,acpi->pm1b,(io->in16(io->context,acpi->pm1b)&~0x3c00u)|((uint16_t)acpi->sleep_b<<10)|(1u<<13));
    io->wait(io->context,10);event(io,HAL_MACHINE_SHUTDOWN_FAILED);return HAL_DEVICE_IO;
}
