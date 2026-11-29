#include <hal/device.h>
#include <hal/interrupts.h>
static struct hal_device_info catalog[HAL_DEVICE_MAX];
static size_t count;
static bool equal(const char *a,const char *b) { while(*a && *a==*b) { ++a;++b; }return *a==*b; }
hal_device_id hal_device_register(const char *name,enum hal_device_class kind,enum hal_device_bus bus) {
    if(!name || !*name || (unsigned int)kind>HAL_DEVICE_OTHER || (unsigned int)bus>HAL_DEVICE_USB)return 0;
    size_t length=0;while(length<HAL_DEVICE_NAME && name[length])++length;
    if(length==HAL_DEVICE_NAME)return 0;
    hal_interrupt_state_t flags=hal_interrupt_save();hal_device_id id=0;
    for(size_t i=0;i<count;++i)if(equal(name,catalog[i].name))goto done;
    if(count==HAL_DEVICE_MAX)goto done;
    id=(hal_device_id)++count;
    catalog[id-1]=(struct hal_device_info){.id=id,.kind=kind,.bus=bus};
    for(size_t i=0;i<=length;++i)catalog[id-1].name[i]=name[i];
done:hal_interrupt_restore(flags);return id;
}
bool hal_device_set_state(hal_device_id id,enum hal_device_state state,enum hal_device_error error) {
    if((unsigned int)state>HAL_DEVICE_FAILED || (unsigned int)error>HAL_DEVICE_NO_SPACE)return false;
    if((state<=HAL_DEVICE_READY && error!=HAL_DEVICE_OK) || (state>=HAL_DEVICE_UNAVAILABLE && error==HAL_DEVICE_OK))return false;
    hal_interrupt_state_t flags=hal_interrupt_save();bool ok=id && id<=count;
    if(ok) {
        enum hal_device_state old=catalog[id-1].state;
        ok=(state==HAL_DEVICE_INITIALIZING && old!=HAL_DEVICE_INITIALIZING) ||
            (old==HAL_DEVICE_INITIALIZING && state>=HAL_DEVICE_READY) ||
            (old==HAL_DEVICE_READY && state==HAL_DEVICE_FAILED);
        if(ok) { catalog[id-1].state=state;catalog[id-1].error=error; }
    }
    hal_interrupt_restore(flags);return ok;
}
bool hal_device_info(hal_device_id id,struct hal_device_info *out) {
    hal_interrupt_state_t flags=hal_interrupt_save();bool ok=out && id && id<=count;
    if(ok)*out=catalog[id-1];
    hal_interrupt_restore(flags);return ok;
}
bool hal_device_find(const char *name,struct hal_device_info *out) {
    if(!name || !out)return false;
    hal_interrupt_state_t flags=hal_interrupt_save();bool found=false;
    for(size_t i=0;i<count;++i)if(equal(name,catalog[i].name)) { *out=catalog[i];found=true;break; }
    hal_interrupt_restore(flags);return found;
}
size_t hal_device_count(void) { hal_interrupt_state_t flags=hal_interrupt_save();size_t n=count;hal_interrupt_restore(flags);return n; }
const char *hal_device_state_name(enum hal_device_state state) {
    static const char *const names[]={"uninitialized","initializing","ready","unavailable","failed"};
    return (unsigned int)state<=HAL_DEVICE_FAILED ? names[state]:"invalid";
}
