#ifndef NEXUS_HAL_DEVICE_H
#define NEXUS_HAL_DEVICE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
enum hal_device_error { HAL_DEVICE_OK,HAL_DEVICE_ARGUMENT,HAL_DEVICE_RANGE,HAL_DEVICE_READ_ONLY,
    HAL_DEVICE_UNSUPPORTED,HAL_DEVICE_NO_DEVICE,HAL_DEVICE_TIMEOUT,HAL_DEVICE_IO,HAL_DEVICE_BUSY,
    HAL_DEVICE_OFFLINE,HAL_DEVICE_CONTEXT,HAL_DEVICE_BAD_DATA,HAL_DEVICE_NO_SPACE };
enum hal_device_class { HAL_DEVICE_SERIAL,HAL_DEVICE_INPUT,HAL_DEVICE_BLOCK,HAL_DEVICE_VIDEO,HAL_DEVICE_CONTROLLER,HAL_DEVICE_OTHER };
enum hal_device_bus { HAL_DEVICE_PLATFORM,HAL_DEVICE_PCI,HAL_DEVICE_VIRTUAL,HAL_DEVICE_USB };
enum hal_device_state { HAL_DEVICE_UNINITIALIZED,HAL_DEVICE_INITIALIZING,HAL_DEVICE_READY,HAL_DEVICE_UNAVAILABLE,HAL_DEVICE_FAILED };
enum { HAL_DEVICE_MAX=32,HAL_DEVICE_NAME=24 };
typedef unsigned int hal_device_id;
struct hal_device_info { hal_device_id id;char name[HAL_DEVICE_NAME];enum hal_device_class kind;enum hal_device_bus bus;enum hal_device_state state;enum hal_device_error error; };
/* Boot-time registration, stable IDs; no hotplug/unregister. Snapshots preserve
 * local IRQ state, not an SMP synchronization or a transport implementation. */
hal_device_id hal_device_register(const char *,enum hal_device_class,enum hal_device_bus);
bool hal_device_set_state(hal_device_id,enum hal_device_state,enum hal_device_error);
bool hal_device_info(hal_device_id,struct hal_device_info *);
bool hal_device_find(const char *,struct hal_device_info *);
size_t hal_device_count(void);
const char *hal_device_state_name(enum hal_device_state);
#endif
