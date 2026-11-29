#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <devices.h>
#include <hal/device.h>
#include <hal/interrupts.h>
#include <ui.h>
#include <table.h>
static char output[16384];
static size_t columns=80;
void ui_write(const char *s) { assert(strlen(output)+strlen(s)<sizeof output);strcat(output,s); }
void ui_error(const char *s) { ui_write(s);ui_write("\n"); }
void ui_usage(const struct shell_command *c) { assert(c);ui_write(msg(c->syntax)); }
size_t console_columns(void) { return columns; }
void table_print(const struct text_table *t,const char *const *cells) {
    char line[TABLE_LINE];assert(table_format(t,cells,line,sizeof line));ui_write(line);
}
void table_header(const struct text_table *t) {
    const char *cells[TABLE_COLUMNS];for(size_t i=0;i<t->count;++i)cells[i]=t->columns[i].heading;table_print(t,cells);
}
static void run(char *id) {
    output[0]=0;char *args[]={"devices",id};devices_command(id ? 2:1,args);
}
int main(void) {
    assert(i18n_set("en-US"));run(NULL);assert(strstr(output,"No registered devices."));
    const char *kinds[]={"Serial","Input","Block","Video","Controller","Other"};
    const char *buses[]={"Platform","PCI","Virtual","USB"};
    const char *states[]={"Uninitialized","Initializing","Ready","Unavailable","Failed"};
    struct hal_device_info before[HAL_DEVICE_MAX];
    for(unsigned int i=0;i<HAL_DEVICE_MAX;++i) {
        char name[24];snprintf(name,sizeof name,"device-%u",i);
        hal_device_id id=hal_device_register(name,i%6,i%4);assert(id==i+1);
        if(i%5)assert(hal_device_set_state(id,HAL_DEVICE_INITIALIZING,HAL_DEVICE_OK));
        if(i%5>=2)assert(hal_device_set_state(id,i%5,i%5==2 ? HAL_DEVICE_OK:i%5==3 ? HAL_DEVICE_NO_DEVICE:HAL_DEVICE_IO));
        assert(hal_device_info(id,&before[i]));
        char number[21];text_u64(number,id);run(number);
        assert(strstr(output,name) && strstr(output,kinds[i%6]) && strstr(output,buses[i%4]) && strstr(output,states[i%5]));
        assert(strstr(output,"Error code: ") && strstr(output,"Last error: "));
    }
    run(NULL);assert(strstr(output,"Name") && strstr(output,"Class") && strstr(output,"Bus") && strstr(output,"State"));
    assert(strstr(output,"device-31"));size_t lines=0;for(char *p=output;*p;++p)lines+=*p=='\n';assert(lines==33);
    for(unsigned int i=0;i<HAL_DEVICE_MAX;++i) { struct hal_device_info after;assert(hal_device_info(i+1,&after));assert(!memcmp(&before[i],&after,sizeof after)); }
    const char *bad[]={"","0","-1","+1","1x","0x1","1.0"," 1","4294967296","999999999999999999999999999999"};
    for(size_t i=0;i<sizeof bad/sizeof *bad;++i) { run((char *)bad[i]);assert(strstr(output,"Invalid ID:")); }
    run("33");assert(strstr(output,"Device not found."));run("4294967295");assert(strstr(output,"Device not found."));
    run("0001");assert(strstr(output,"ID: 1\n"));
    output[0]=0;char *extra[]={"devices","1","2"};devices_command(3,extra);assert(strstr(output,"devices [ID]"));
    const char *errors[]={"No error","Invalid argument","Out of range","Read only","Unsupported","No device","Timeout","Input/output failure","Busy","Offline","Invalid context","Invalid data","No space"};
    for(unsigned int e=0;e<=HAL_DEVICE_NO_SPACE;++e) {
        assert(hal_device_set_state(1,HAL_DEVICE_INITIALIZING,HAL_DEVICE_OK));
        assert(hal_device_set_state(1,e ? HAL_DEVICE_FAILED:HAL_DEVICE_READY,e));run("1");assert(strstr(output,errors[e]));
    }
    assert(i18n_set("pt-BR"));assert(hal_device_set_state(1,HAL_DEVICE_INITIALIZING,HAL_DEVICE_OK));
    assert(hal_device_set_state(1,HAL_DEVICE_FAILED,HAL_DEVICE_IO));run("1");
    assert(strstr(output,"Nome: device-0") && strstr(output,"Barramento: Plataforma") && strstr(output,"Estado: Falha"));
    assert(strstr(output,"Código do erro: 7") && strstr(output,"Último erro: Falha de entrada/saída"));
    columns=55;run(NULL);assert(strstr(output,"Classe") && strstr(output,"Barramento") && strstr(output,"device-31"));
    hal_interrupt_disable();run("1");assert(!hal_interrupts_enabled());hal_interrupt_enable();
    const struct shell_command *c=shell_find("DEVICES");assert(c && c->min==0 && c->max==1 && !c->paths);
    assert(strstr(msg_locale(c->description,LOCALE_EN_US),"registered devices"));
    assert(strstr(msg_locale(c->description,LOCALE_PT_BR),"dispositivos registrados"));
    puts("OK: devices listing/details, all classes/buses/states/errors, locales, IDs and read-only snapshots");
}
