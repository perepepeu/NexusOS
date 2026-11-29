#include <hal/calendar.h>
#include <io.h>
static unsigned int cmos(unsigned int reg) { outb(0x70,(uint8_t)reg); return inb(0x71); }
static unsigned int decimal(unsigned int value,bool binary) {
    if(binary) return value;
    return (value&15)>9 || (value>>4)>9 ? 255:(value&15)+(value>>4)*10;
}
bool hal_calendar_read(struct hal_calendar_time *out) {
    if (!out) return false;
    for(unsigned int attempt=0;attempt<8;++attempt) {
        hal_interrupt_state_t flags=hal_interrupt_save();
        if(cmos(10)&128) { hal_interrupt_restore(flags); continue; }
        unsigned int second=cmos(0),minute=cmos(2),hour=cmos(4),day=cmos(7),month=cmos(8),year=cmos(9),century=cmos(0x32),mode=cmos(11);
        bool stable=second==cmos(0) && !(cmos(10)&128); hal_interrupt_restore(flags);
        if(!stable) continue;
        bool binary=(mode&4)!=0,pm=(hour&128)!=0;
        second=decimal(second,binary); minute=decimal(minute,binary); hour=decimal(hour&127,binary);
        day=decimal(day,binary); month=decimal(month,binary); year=decimal(year,binary); century=decimal(century,binary);
        if(!(mode&2)) { if(hour<1 || hour>12) return false; hour=hour%12+(pm ? 12:0); }
        if(century<19 || century>21) century=20;
        if(year>99) return false;
        year+=century*100;
        struct hal_calendar_time time = {.year=year,.month=month,.day=day,.hour=hour,.minute=minute,.second=second};
        if(!hal_calendar_valid(&time)) return false;
        *out=time; return true;
    }
    return false;
}
