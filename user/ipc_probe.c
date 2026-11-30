#include <elf_runtime.h>
#include <gui_ipc.h>
#define CHECK(c,n) do { if (!(c)) return (n); } while (0)
static const char immutable[]="GUI-USER-OK\n";
static struct gui_message make(uint16_t opcode,uint64_t epoch,uint64_t object,uint64_t id) {
    return (struct gui_message){.minor=1,.opcode=opcode,.bytes=64,.request_id=id,.epoch=epoch,.object=object};
}
int elf_main(const uint64_t *stack) {
    CHECK(elf_start_valid(stack,"ipc-probe"),101);
    CHECK(gui_open((void *)0)==-USER_EFAULT,102);
    struct gui_connection c;CHECK(!gui_open(&c) && c.handle && c.epoch,103);
    CHECK(nexus_syscall3(USER_SYSCALL_GUI_OPEN,(uintptr_t)&c,15,0)==-USER_EINVAL,104);
    struct gui_packet p;CHECK(gui_receive(c.handle,&p,0)==-USER_EAGAIN,105);
    CHECK(gui_receive(c.handle,&p,20)==-USER_ETIMEDOUT,106);
    CHECK(gui_receive(c.handle,&p,60001)==-USER_EINVAL,107);
    struct gui_message m=make(GUI_REQUEST_CREATE,c.epoch,0,1);m.data[0]=320;m.data[1]=200;
    CHECK(nexus_syscall3(USER_SYSCALL_GUI_SEND,c.handle,(uintptr_t)&m,63)==-USER_EINVAL,108);
    CHECK(nexus_syscall3(USER_SYSCALL_GUI_SEND,c.handle,UINT64_MAX-31,64)==-USER_EFAULT,109);
    CHECK(gui_send(c.handle^1,&m)==-USER_EACCES && gui_close(c.handle^1)==-USER_EACCES,110);
    CHECK(gui_receive(c.handle^1,&p,0)==-USER_EACCES,111);
    m.reserved=1;CHECK(gui_send(c.handle,&m)==-USER_EINVAL,112);m.reserved=0;
    ++m.epoch;CHECK(gui_send(c.handle,&m)==-USER_EINVAL,113);--m.epoch;
    CHECK(!gui_send(c.handle,&m),114);
    CHECK(gui_receive(c.handle,(void *)immutable,0)==-USER_EFAULT,115);
    CHECK(!gui_receive(c.handle,&p,2000) && p.message.opcode==GUI_EVENT_CREATED && p.sender!=0 && p.message.epoch==c.epoch,116);
    uint64_t window=p.message.object;CHECK(window,117);
    m=make(GUI_EVENT_FOCUS,c.epoch,window,0);m.flags=GUI_MESSAGE_EVENT;m.data[0]=1;
    CHECK(gui_send(c.handle,&m)==-USER_EACCES,118);
    const uint16_t requests[]={GUI_REQUEST_RESIZE,GUI_REQUEST_MINIMIZE,GUI_REQUEST_MAXIMIZE,GUI_REQUEST_RESTORE};
    const uint16_t events[]={GUI_EVENT_RESIZED,GUI_EVENT_MINIMIZED,GUI_EVENT_MAXIMIZED,GUI_EVENT_RESTORED};
    for (unsigned int i=0;i<4;++i) {
        m=make(requests[i],c.epoch,window,i+2);if (!i) { m.data[0]=640;m.data[1]=480; }
        CHECK(!gui_send(c.handle,&m),120+(int)i);
        CHECK(!gui_receive(c.handle,&p,2000) && p.message.object==window && p.message.opcode==events[i],130+(int)i);
    }
    m=make(GUI_REQUEST_RESTORE,c.epoch,window,6);CHECK(!gui_send(c.handle,&m),140);
    CHECK(!gui_receive(c.handle,&p,10000) && p.message.opcode==GUI_EVENT_FOCUS && p.message.data[0]==1,141);
    unsigned int input=0;
    while (input!=15) {
        CHECK(!gui_receive(c.handle,&p,10000) && p.sender==0 && p.message.object==window,142);
        if (p.message.opcode==GUI_EVENT_KEY && p.message.data[3]=='a' && p.message.data[5]) input|=1;
        if (p.message.opcode==GUI_EVENT_MOVE) input|=2;
        if (p.message.opcode==GUI_EVENT_BUTTON && p.message.data[3]) input|=4;
        if (p.message.opcode==GUI_EVENT_SCROLL && p.message.data[2]) input|=8;
    }
    m=make(GUI_REQUEST_CLOSE,c.epoch,window,7);CHECK(!gui_send(c.handle,&m),143);
    /* Release events already queued by hardware may precede lifecycle events. */
    do { CHECK(!gui_receive(c.handle,&p,2000),144); } while (p.message.opcode!=GUI_EVENT_FOCUS);
    CHECK(!p.message.data[0],145);
    CHECK(!gui_receive(c.handle,&p,2000) && p.message.opcode==GUI_EVENT_CLOSED,146);
    CHECK(gui_send(c.handle,&m)==-USER_EACCES,147);
    CHECK(!gui_close(c.handle) && gui_close(c.handle)==-USER_EACCES,148);
    CHECK(sys_write(1,immutable,sizeof immutable-1)==sizeof immutable-1,149);
    return 0;
}
