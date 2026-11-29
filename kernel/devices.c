#include <devices.h>
#include <hal/device.h>
#include <ui.h>
#include <table.h>
#include <console.h>
#include <limits.h>
static const enum message_id classes[]={M_DEVICES_SERIAL,M_DEVICES_INPUT,M_DEVICES_BLOCK,M_DEVICES_VIDEO,M_DEVICES_CONTROLLER,M_DEVICES_OTHER};
static const enum message_id buses[]={M_DEVICES_PLATFORM,M_DEVICES_PCI,M_DEVICES_VIRTUAL,M_DEVICES_USB};
static const enum message_id states[]={M_DEVICES_UNINITIALIZED,M_DEVICES_INITIALIZING,M_DEVICES_READY,M_DEVICES_UNAVAILABLE,M_DEVICES_FAILED};
static const enum message_id errors[]={M_DEVICES_OK,M_DEVICES_ARGUMENT,M_DEVICES_RANGE,M_DEVICES_READ_ONLY,M_DEVICES_UNSUPPORTED,M_DEVICES_NO_DEVICE,M_DEVICES_TIMEOUT,M_DEVICES_IO,M_DEVICES_BUSY,M_DEVICES_OFFLINE,M_DEVICES_CONTEXT,M_DEVICES_BAD_DATA,M_DEVICES_NO_SPACE};
static const char *label(const enum message_id *ids,size_t count,unsigned int value) {
    return msg(value<count ? ids[value]:M_DEVICES_UNKNOWN);
}
#define LABEL(array,value) label(array,sizeof array/sizeof *array,(unsigned int)(value))
static void field(enum message_id heading,const char *value) {
    ui_write(msg(heading));ui_write(": ");ui_write(value);ui_write("\n");
}
static bool parse_id(const char *text,hal_device_id *out) {
    unsigned int value=0;
    if(!text || !*text)return false;
    while(*text) {
        if(*text<'0' || *text>'9')return false;
        unsigned int digit=(unsigned int)(*text++-'0');
        if(value>(UINT_MAX-digit)/10)return false;
        value=value*10+digit;
    }
    if(!value)return false;
    *out=value;return true;
}
void devices_command(unsigned int argc,char **argv) {
    if(argc<1 || argc>2) { ui_usage(shell_find("devices"));return; }
    struct hal_device_info info;
    if(argc==2) {
        hal_device_id id;
        if(!parse_id(argv[1],&id)) { ui_error(msg(M_DEVICES_INVALID_ID));return; }
        if(!hal_device_info(id,&info)) { ui_error(msg(M_DEVICES_NOT_FOUND));return; }
        char number[21];text_u64(number,info.id);field(M_DEVICES_ID,number);
        field(M_DEVICES_NAME,info.name);field(M_DEVICES_CLASS,LABEL(classes,info.kind));
        field(M_DEVICES_BUS,LABEL(buses,info.bus));field(M_DEVICES_STATE,LABEL(states,info.state));
        text_u64(number,info.error);field(M_DEVICES_ERROR_CODE,number);
        field(M_DEVICES_ERROR,LABEL(errors,info.error));return;
    }
    size_t count=hal_device_count();
    if(!count) { ui_write(msg(M_DEVICES_EMPTY));ui_write("\n");return; }
    const struct table_column columns[]={{msg(M_DEVICES_ID),2,true},{msg(M_DEVICES_NAME),1,false},
        {msg(M_DEVICES_CLASS),1,false},{msg(M_DEVICES_BUS),1,false},{msg(M_DEVICES_STATE),1,false}};
    struct text_table table;table_init(&table,columns,5);
    /* IDs are contiguous and never removed; each query copies current metadata. */
    for(size_t i=1;i<=count;++i)if(hal_device_info((hal_device_id)i,&info)) {
        char number[21];text_u64(number,info.id);
        const char *cells[]={number,info.name,LABEL(classes,info.kind),LABEL(buses,info.bus),LABEL(states,info.state)};
        for(size_t column=0;column<5;++column)table_measure(&table,column,cells[column]);
    }
    table_fit(&table,console_columns(),1);table_header(&table);
    for(size_t i=1;i<=count;++i)if(hal_device_info((hal_device_id)i,&info)) {
        char number[21];text_u64(number,info.id);
        const char *cells[]={number,info.name,LABEL(classes,info.kind),LABEL(buses,info.bus),LABEL(states,info.state)};
        table_print(&table,cells);
    }
}
