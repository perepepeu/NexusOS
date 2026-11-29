#ifndef NEXUS_HAL_MACHINE_IO_H
#define NEXUS_HAL_MACHINE_IO_H
#include <hal/device.h>
enum hal_machine_event {
    HAL_MACHINE_REBOOT_REQUEST,HAL_MACHINE_RESET_FIRMWARE,HAL_MACHINE_RESET_FALLBACK,HAL_MACHINE_REBOOT_FAILED,
    HAL_MACHINE_SHUTDOWN_UNSUPPORTED,HAL_MACHINE_ENABLE_TIMEOUT,HAL_MACHINE_SHUTDOWN_REQUEST,HAL_MACHINE_SHUTDOWN_FAILED
};
/* Trusted, injectable operations. wait uses logical HAL ticks with IRQs enabled;
 * drain transmits pending serial diagnostics; notify may not recurse into power. */
struct hal_machine_io {
    uint8_t (*in8)(void *,uint16_t);
    uint16_t (*in16)(void *,uint16_t);
    void (*out8)(void *,uint16_t,uint8_t);
    void (*out16)(void *,uint16_t,uint16_t);
    void (*wait)(void *,uint64_t);
    void (*drain)(void *);
    void (*notify)(void *,enum hal_machine_event);
    void *context;
};
struct hal_machine_reset { uint16_t port;uint8_t value; };
/* Architecture-selected reset, including its existing alternative mechanism. */
enum hal_device_error hal_machine_reboot(const struct hal_machine_reset *,const struct hal_machine_io *);
#endif
