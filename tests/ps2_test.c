#include <ps2.h>
#include <assert.h>
#include <stdio.h>
static uint8_t queue[64],config;
static unsigned int head,tail,mode,resends,device_writes;
static bool config_next,auxiliary,parity,reject;
static void push(uint8_t byte) { assert(tail<sizeof queue);queue[tail++]=byte; }
uint8_t inb(uint16_t port) {
    if(port==0x64) {
        if(mode==1)return 0xff;
        if(mode==2)return 2;
        return head<tail ? 1|(auxiliary ? 0x20:0)|(parity ? 0x80:0):0;
    }
    assert(port==0x60 && head<tail);return queue[head++];
}
void outb(uint16_t port,uint8_t byte) {
    if(port==0x64) {
        if(byte==0x20)push(config);
        if(byte==0x60)config_next=true;
        return;
    }
    assert(port==0x60);
    if(config_next) { config=byte;config_next=false;return; }
    ++device_writes;
    if(reject)push(0xfc);
    else if(byte==0xf5 && resends) { --resends;push(0xfe); }
    else push(0xfa);
}
void hal_cpu_relax(void) {}
static void reset(void) { head=tail=mode=resends=device_writes=0;config=4;config_next=auxiliary=parity=reject=false; }
int main(void) {
    reset();resends=1;assert(ps2_keyboard_start()==HAL_DEVICE_OK && device_writes==5 && (config&0x43)==0x41);
    uint8_t byte=123;assert(ps2_keyboard_read(&byte)==HAL_DEVICE_BUSY && byte==123);
    push(0x1e);assert(ps2_keyboard_read(&byte)==HAL_DEVICE_OK && byte==0x1e);
    auxiliary=true;push(0x22);assert(ps2_keyboard_read(&byte)==HAL_DEVICE_UNSUPPORTED && byte==0x1e);
    auxiliary=false;parity=true;push(0x33);assert(ps2_keyboard_read(&byte)==HAL_DEVICE_IO && byte==0x1e);
    assert(ps2_keyboard_read(NULL)==HAL_DEVICE_ARGUMENT);
    reset();mode=1;assert(ps2_keyboard_start()==HAL_DEVICE_NO_DEVICE);
    reset();mode=2;assert(ps2_keyboard_start()==HAL_DEVICE_TIMEOUT);
    reset();reject=true;assert(ps2_keyboard_start()==HAL_DEVICE_IO);
    reset();parity=true;assert(ps2_keyboard_start()==HAL_DEVICE_IO);
    puts("OK: PS/2 ACK/resend, configuracao, bytes AUX/paridade, ausencia, timeout e rejeicao.");
}
