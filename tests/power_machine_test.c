#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <platform/power.h>
struct state {
    unsigned reads8,reads16,writes,drains,waits,enable_at,busy_reads;
    uint64_t ticks;
    uint16_t initial,ports[4],values[4];
    enum hal_machine_event events[8];unsigned count;
};
static uint8_t read8(void *p,uint16_t port) {
    struct state *s=p;assert(port==0x64);return ++s->reads8<=s->busy_reads ? 2:0;
}
static uint16_t read16(void *p,uint16_t port) {
    struct state *s=p;assert(port==0x404 || port==0x408);++s->reads16;
    return s->initial | (s->enable_at && s->ticks>=s->enable_at ? 1:0);
}
static void write16(void *p,uint16_t port,uint16_t value) {
    struct state *s=p;assert(s->writes<4);s->ports[s->writes]=port;s->values[s->writes++]=value;
}
static void write8(void *p,uint16_t port,uint8_t value) { write16(p,port,value); }
static void wait_ticks(void *p,uint64_t ticks) { struct state *s=p;s->ticks+=ticks;++s->waits; }
static void drain(void *p) { ++((struct state *)p)->drains; }
static void notify(void *p,enum hal_machine_event e) {
    struct state *s=p;assert(s->count<8);s->events[s->count++]=e;
}
int main(void) {
    struct state s={.initial=0xc3ff};
    struct hal_machine_io io={read8,read16,write8,write16,wait_ticks,drain,notify,&s};
    struct platform_acpi_power acpi={.pm1a=0x404,.pm1b=0x408,.smi_port=0xb2,.acpi_enable=0xa1,
        .sleep_a=5,.sleep_b=6,.sleep_supported=true};
    assert(platform_power_s5(&acpi,&io)==HAL_DEVICE_IO);
    assert(s.writes==2 && s.ports[0]==0x404 && s.ports[1]==0x408);
    assert(s.values[0]==((s.initial&~0x3c00u)|(5u<<10)|(1u<<13)));
    assert(s.values[1]==((s.initial&~0x3c00u)|(6u<<10)|(1u<<13)));
    assert(s.ticks==10 && s.drains==1 && s.events[0]==HAL_MACHINE_SHUTDOWN_REQUEST);
    assert(s.events[1]==HAL_MACHINE_SHUTDOWN_FAILED);
    memset(&s,0,sizeof(s));s.enable_at=3;acpi.pm1b=0;
    assert(platform_power_s5(&acpi,&io)==HAL_DEVICE_IO);
    assert(s.writes==2 && s.ports[0]==0xb2 && s.values[0]==0xa1 && s.ports[1]==0x404);
    assert(s.ticks==13 && s.waits==4);
    memset(&s,0,sizeof(s));assert(platform_power_s5(&acpi,&io)==HAL_DEVICE_TIMEOUT);
    assert(s.writes==1 && s.ticks==100 && !s.drains && s.events[0]==HAL_MACHINE_ENABLE_TIMEOUT);
    memset(&s,0,sizeof(s));acpi.smi_port=0;
    assert(platform_power_s5(&acpi,&io)==HAL_DEVICE_UNSUPPORTED && !s.writes && !s.ticks);
    acpi.sleep_supported=false;s.reads16=0;
    assert(platform_power_s5(&acpi,&io)==HAL_DEVICE_UNSUPPORTED && !s.reads16);
    assert(platform_power_s5(NULL,&io)==HAL_DEVICE_ARGUMENT);
    acpi.sleep_supported=true;acpi.sleep_a=8;
    assert(platform_power_s5(&acpi,&io)==HAL_DEVICE_BAD_DATA && !s.writes);
    acpi.sleep_a=5;assert(platform_power_s5(&acpi,NULL)==HAL_DEVICE_ARGUMENT);
    struct hal_machine_reset reset={0xcf9,6};memset(&s,0,sizeof(s));s.busy_reads=3;
    assert(hal_machine_reboot(&reset,&io)==HAL_DEVICE_IO);
    assert(s.writes==2 && s.ports[0]==0xcf9 && s.values[0]==6);
    assert(s.ports[1]==0x64 && s.values[1]==0xfe && s.reads8==4 && s.ticks==20 && s.drains==3);
    assert(s.count==4 && s.events[0]==HAL_MACHINE_REBOOT_REQUEST && s.events[1]==HAL_MACHINE_RESET_FIRMWARE);
    assert(s.events[2]==HAL_MACHINE_RESET_FALLBACK && s.events[3]==HAL_MACHINE_REBOOT_FAILED);
    memset(&s,0,sizeof(s));reset.port=0;
    assert(hal_machine_reboot(&reset,&io)==HAL_DEVICE_IO && s.writes==1 && s.ticks==10);
    memset(&s,0,sizeof(s));s.busy_reads=1000000;
    assert(hal_machine_reboot(&reset,&io)==HAL_DEVICE_TIMEOUT && !s.writes && !s.ticks && s.reads8==1000000);
    assert(hal_machine_reboot(NULL,&io)==HAL_DEVICE_ARGUMENT);
    assert(hal_machine_reboot(&reset,NULL)==HAL_DEVICE_ARGUMENT);
    puts("OK: ACPI S5, enable/timeout and x86 reset/fallback with injected I/O");
}
