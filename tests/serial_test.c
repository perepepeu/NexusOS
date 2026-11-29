#include <serial.h>
#include <hal/interrupts.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t status=0x60;
static char output[64];
static size_t used;
static bool configuring;
static int budget=-1;
uint8_t inb(uint16_t port) { assert(port==0x3fd);return budget==0 ? 0:status; }
void outb(uint16_t port,uint8_t value) {
    if(configuring)return;
    assert(port==0x3f8 && !hal_interrupts_enabled() && used<sizeof output);
    output[used++]=(char)value;if(budget>0)--budget;
}
int main(void) {
    configuring=true;hal_interrupt_disable();assert(serial_driver_init()==HAL_DEVICE_OK);
    struct hal_device_info info;assert(hal_device_find("serial0",&info) && info.state==HAL_DEVICE_READY && !hal_interrupts_enabled());
    configuring=false;hal_interrupt_enable();
    serial_write_n("A\nB",3);assert(used==4 && !memcmp(output,"A\r\nB",4) && hal_interrupts_enabled());
    size_t completed=99;budget=1;used=0;
    assert(serial_write_checked("AB",2,&completed)==HAL_DEVICE_TIMEOUT && completed==1 && used==1 && output[0]=='A');
    budget=-1;used=0;assert(serial_write_checked("\n",1,&completed)==HAL_DEVICE_OK && completed==1 && used==2);
    assert(serial_write_checked(NULL,0,&completed)==HAL_DEVICE_OK && completed==0);
    assert(serial_write_checked(NULL,1,&completed)==HAL_DEVICE_ARGUMENT);
    configuring=true;status=0xff;assert(serial_driver_init()==HAL_DEVICE_NO_DEVICE);
    assert(hal_device_find("serial0",&info) && info.state==HAL_DEVICE_UNAVAILABLE && hal_device_count()==1);
    assert(serial_write_checked("A",1,&completed)==HAL_DEVICE_NO_DEVICE && completed==0);
    status=0x60;assert(serial_driver_init()==HAL_DEVICE_OK && hal_device_count()==1);
    puts("OK: UART init/ausencia, estados, CRLF, transferencia parcial, timeout e IRQ.");
}
