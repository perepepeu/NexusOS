#include <ps2.h>
#include <ps2_controller.h>
#include <ps2_mouse.h>
#include <assert.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>
struct entry { uint8_t byte,status; };
static struct entry fifo[256];
static unsigned int head,tail,mode,resends,writes,kbd_bytes,mouse_bytes,io_errors;
static uint8_t config=4,id,rate_history[3];
static bool config_next,aux_next,rate_next,missing,reject,parity,probe_fail,standard,interleave,bad_bat,bad_id;
static void push(unsigned int aux,uint8_t byte) {
    if (head==tail) head=tail=0;
    assert(tail<256);fifo[tail++]=(struct entry){byte,(uint8_t)((aux ? 0x20:0)|(parity ? 0x80:0))};
}
uint8_t inb(uint16_t port) {
    if (port==0x64) { if (mode==1) return 0xff;if (mode==2) return 2;return head<tail ? 1|fifo[head].status:0; }
    assert(port==0x60 && head<tail);return fifo[head++].byte;
}
void outb(uint16_t port,uint8_t value) {
    if (port==0x64) {
        if (value==0x20) push(0,config);
        if (value==0x60) config_next=true;
        if (value==0xd4) aux_next=true;
        if (value==0xa9) push(0,probe_fail ? 1:0);
        if (value==0xad) config|=0x10;
        if (value==0xa7) config|=0x20;
        if (value==0xae) config&=~0x10;
        if (value==0xa8) config&=~0x20;
        return;
    }
    assert(port==0x60);
    if (config_next) { config=value;config_next=false;return; }
    unsigned int aux=aux_next;aux_next=false;++writes;
    if (aux && missing) return;
    if (aux && interleave) { push(0,0x1e);interleave=false; }
    if (reject) { push(aux,0xfc);return; }
    if (value==0xf5 && resends) { --resends;push(aux,0xfe);return; }
    push(aux,0xfa);
    if (!aux) return;
    if (rate_next) {
        rate_next=false;rate_history[0]=rate_history[1];rate_history[1]=rate_history[2];rate_history[2]=value;
        if (!standard && rate_history[0]==200 && rate_history[1]==100 && rate_history[2]==80) id=3;
    } else if (value==0xf3) rate_next=true;
    else if (value==0xff) { id=0;push(1,bad_bat ? 0xab:0xaa);push(1,0); }
    else if (value==0xf2) push(1,bad_id ? 5:id);
}
void hal_cpu_relax(void) {}
static void receive(void *context,uint8_t byte,enum hal_device_error error) {
    (void)byte;if (error!=HAL_DEVICE_OK) ++io_errors;
    if (context) ++mouse_bytes;else ++kbd_bytes;
}
static void test(unsigned int n) {
    if (n==1) { mode=1;assert(ps2_keyboard_start()==HAL_DEVICE_NO_DEVICE);return; }
    if (n==2) { mode=2;assert(ps2_keyboard_start()==HAL_DEVICE_TIMEOUT);return; }
    if (n==3) { parity=true;assert(ps2_keyboard_start()==HAL_DEVICE_IO);return; }
    assert(ps2_bind(PS2_KEYBOARD,receive,NULL));assert(ps2_bind(PS2_MOUSE,receive,(void *)1));
    resends=1;assert(ps2_keyboard_start()==HAL_DEVICE_OK && writes==5 && (config&0x43)==0x41);
    uint8_t keyboard=config,id_out=99;
    if (n==4) missing=true;
    if (n==5) reject=true;
    if (n==6) probe_fail=true;
    if (n==7) standard=true;
    if (n==8) bad_bat=true;
    if (n==9) bad_id=true;
    if (n==10) resends=4;
    interleave=true;
    enum hal_device_error expected=n==4 || n==6 || n==10 ? HAL_DEVICE_NO_DEVICE:n==5 ? HAL_DEVICE_IO:n==8 ? HAL_DEVICE_BAD_DATA:n==9 ? HAL_DEVICE_UNSUPPORTED:HAL_DEVICE_OK;
    assert(ps2_mouse_start(&id_out)==expected);
    assert((config&0x51)==(keyboard&0x51)); /* IRQ1, keyboard clock and translation preserved. */
    if (expected==HAL_DEVICE_OK) {
        assert(id_out==(standard ? 0:3) && (config&0x73)==0x43);
        assert(kbd_bytes==1);
        push(1,8);push(0,0x30);push(1,0);push(1,0);ps2_poll();
        assert(mouse_bytes==3 && kbd_bytes==2);
        parity=true;push(1,0x12);ps2_poll();assert(io_errors==1);
    } else {
        assert(id_out==99 && !(config&2) && (config&0x20));
        unsigned int before=kbd_bytes;push(0,0x30);ps2_poll();assert(kbd_bytes==before+1);
        if (n==10) assert(writes==8);
    }
}
int main(void) {
    for (unsigned int n=0;n<11;++n) {
        pid_t pid=fork();assert(pid>=0);if (!pid) { test(n);_exit(0); }
        int status;assert(waitpid(pid,&status,0)==pid && WIFEXITED(status) && WEXITSTATUS(status)==0);
    }
    puts("OK: shared PS/2 ACK/resend, cross-port routing, config preservation, 3/4-byte negotiation, absent/timeout/parity/BAT/ID failures.");
}
