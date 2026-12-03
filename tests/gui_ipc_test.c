#include <gui_ipc_core.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static struct gui_broker b;
static uint64_t request_id;
static struct gui_message message(uint16_t opcode,uint64_t object) {
    struct gui_message m=gui_message_new(opcode,b.epoch,object);
    if (opcode<GUI_EVENT_KEY) m.request_id=++request_id;
    if (opcode==GUI_REQUEST_CREATE || opcode==GUI_EVENT_CREATED || opcode==GUI_REQUEST_RESIZE || opcode==GUI_EVENT_RESIZED) { m.data[0]=640;m.data[1]=480; }
    return m;
}
int main(void) {
    struct gui_packet p;assert(gui_core_open(&b,2)==-USER_ENOTCONN);
    assert(!gui_core_start(&b,1) && gui_core_start(&b,2)==-USER_EBUSY);
    uint64_t server=(uint64_t)gui_core_open(&b,1),a=(uint64_t)gui_core_open(&b,2),c=(uint64_t)gui_core_open(&b,3);
    assert(a!=c && c!=server && gui_core_open(&b,2)==(int64_t)a);
    struct gui_message m=message(GUI_REQUEST_CREATE,0);
    assert(gui_core_send(&b,3,a,&m,5)==-USER_EACCES && gui_core_close(&b,3,a)==-USER_EACCES);
    assert(!gui_core_send(&b,2,a,&m,5));assert(!gui_core_receive(&b,1,server,&p) && p.sender==a && p.timestamp_ns==5);
    assert(gui_core_receive(&b,3,a,&p)==-USER_EACCES);
    for (unsigned int i=0;i<8;++i) {
        struct gui_message bad=m;
        switch (i) { case 0:bad.major=1;break;case 1:bad.minor=2;break;case 2:bad.bytes=63;break;case 3:bad.reserved=1;break;case 4:++bad.epoch;break;case 5:bad.flags=1;break;case 6:bad.data[0]=-1;break;default:bad.data[2]=1; }
        assert(gui_core_send(&b,2,a,&bad,0)==-USER_EINVAL);
    }
    m=message(GUI_EVENT_CREATED,0);assert(gui_core_send(&b,2,a,&m,0)==-USER_EACCES);
    assert(!gui_core_send(&b,1,a,&m,0) && !gui_core_receive(&b,2,a,&p));uint64_t w=p.message.object;assert(w);
    m=message(GUI_REQUEST_CLOSE,w);assert(gui_core_send(&b,3,c,&m,0)==-USER_EACCES);
    m=message(GUI_EVENT_FOCUS,w);m.data[0]=1;assert(!gui_core_send(&b,1,a,&m,0));assert(!gui_core_receive(&b,2,a,&p));
    m=message(GUI_REQUEST_DESKTOP,w);assert(!gui_core_send(&b,2,a,&m,10));assert(!gui_core_receive(&b,1,server,&p) && p.sender==a);
    m=message(GUI_REQUEST_DESKTOP,w);m.data[0]=1;m.data[1]=2;m.data[2]=1;m.data[3]=500;m.data[4]=1;m.data[5]=1;assert(!gui_core_send(&b,2,a,&m,11));assert(!gui_core_receive(&b,1,server,&p));
    m.request_id=++request_id;m.data[3]=5001;assert(gui_core_send(&b,2,a,&m,12)==-USER_EINVAL);m.data[3]=500;assert(gui_core_send(&b,3,c,&m,12)==-USER_EACCES);
    m=message(GUI_EVENT_DESKTOP,w);assert(gui_core_send(&b,2,a,&m,12)==-USER_EACCES);assert(!gui_core_send(&b,1,a,&m,12));assert(!gui_core_receive(&b,2,a,&p) && p.sender==server);m.data[1]=3;assert(gui_core_send(&b,1,a,&m,12)==-USER_EINVAL);
    struct gui_message input=message(GUI_EVENT_MOVE,0);input.data[0]=42;
    for (unsigned int i=0;i<10000;++i) { input.data[0]=(int32_t)i;assert(gui_core_input(&b,&input,i)); }
    assert(!gui_core_receive(&b,2,a,&p) && p.message.data[0]==9999 && p.message.object==w && p.sender==0);
    assert(gui_core_receive(&b,2,a,&p)==-USER_EAGAIN);
    input.data[2]=INT32_MAX;input.data[3]=INT32_MIN;input.data[5]=1;assert(gui_core_input(&b,&input,0));
    input.data[2]=1;input.data[3]=-1;input.data[5]=2;assert(gui_core_input(&b,&input,0));
    assert(!gui_core_receive(&b,2,a,&p) && p.message.data[2]==INT32_MAX && p.message.data[3]==INT32_MIN && p.message.data[5]==3);
    input=message(GUI_EVENT_KEY,0);input.data[5]=1;for (unsigned int i=0;i<GUI_IPC_CAPACITY+3;++i) assert(gui_core_input(&b,&input,0));
    assert(!gui_core_receive(&b,2,a,&p) && p.message.data[5]==1);
    input.data[5]=0;assert(gui_core_input(&b,&input,0)); /* A release after the loss barrier. */
    m=message(GUI_EVENT_CLOSED,w);assert(gui_core_send(&b,1,a,&m,0)==-USER_EAGAIN && b.focus==w);
    for (unsigned int i=1;i<GUI_IPC_CAPACITY;++i) assert(!gui_core_receive(&b,2,a,&p) && p.message.opcode==GUI_EVENT_KEY && p.message.data[5]==1);
    assert(!gui_core_receive(&b,2,a,&p) && p.message.opcode==GUI_EVENT_LOST && p.message.data[0]==3);
    assert(!gui_core_receive(&b,2,a,&p) && p.message.opcode==GUI_EVENT_KEY && p.message.data[5]==0);
    for (unsigned int opcode=GUI_EVENT_RESIZED;opcode<=GUI_EVENT_RESTORED;++opcode) {
        m=message((uint16_t)opcode,w);assert(!gui_core_send(&b,1,a,&m,0) && !gui_core_receive(&b,2,a,&p) && p.message.opcode==opcode);
    }
    m=message(GUI_REQUEST_RESTORE,w);for (unsigned int i=0;i<GUI_IPC_CAPACITY;++i) { m.request_id=++request_id;assert(!gui_core_send(&b,2,a,&m,0)); }
    assert(gui_core_send(&b,2,a,&m,0)==-USER_EINVAL);m.request_id=++request_id;
    assert(gui_core_send(&b,2,a,&m,0)==-USER_EAGAIN);
    struct gui_message other=message(GUI_REQUEST_CREATE,0);assert(!gui_core_send(&b,3,c,&other,0));
    assert(!gui_core_receive(&b,1,server,&p));uint64_t first=p.sender;
    assert(!gui_core_receive(&b,1,server,&p) && p.sender!=first && (p.sender==a || p.sender==c)); /* Round robin. */
    m=message(GUI_EVENT_KEY,w);assert(gui_core_send(&b,1,a,&m,0)==-USER_EINVAL);
    m=message(GUI_EVENT_CLOSED,w);assert(!gui_core_send(&b,1,a,&m,0) && !b.focus && !gui_core_input(&b,&input,0));
    assert(!gui_core_close(&b,2,a) && !gui_core_receive(&b,1,server,&p) && p.message.opcode==GUI_EVENT_DISCONNECTED);
    uint64_t fresh=(uint64_t)gui_core_open(&b,2);assert(fresh!=a && gui_core_receive(&b,2,a,&p)==-USER_EACCES);
    for (uint64_t pid=4;pid<18;++pid) assert(gui_core_open(&b,pid)>0);
    assert(gui_core_open(&b,18)==-USER_ENOSPC);
    gui_core_reap(&b,1);assert(gui_core_receive(&b,2,fresh,&p)==-USER_ENOTCONN);
    assert(!gui_core_start(&b,20) && b.epoch==2 && gui_core_open(&b,2)!=(int64_t)fresh);
    for (unsigned int cycle=0;cycle<1000;++cycle) { uint64_t h=(uint64_t)gui_core_open(&b,30);assert(h>0);gui_core_reap(&b,30); }
    assert(b.notices.count==64 && b.notices.lost==936);
    gui_core_reap(&b,20);for (size_t i=0;i<GUI_IPC_CLIENTS;++i) { struct gui_endpoint empty={0};assert(!memcmp(&b.clients[i],&empty,sizeof empty)); }
    assert(!gui_core_start(&b,1));a=(uint64_t)gui_core_open(&b,2);c=(uint64_t)gui_core_open(&b,3);
    uint64_t d=(uint64_t)gui_core_open(&b,4);m=message(GUI_EVENT_CREATED,0);
    for (unsigned int i=0;i<8;++i) assert(!gui_core_send(&b,1,i<4 ? a:c,&m,0));
    assert(gui_core_send(&b,1,a,&m,0)==-USER_ENOSPC && gui_core_send(&b,1,d,&m,0)==-USER_ENOSPC);
    gui_core_reap(&b,1);
    printf("OK: GUI event/IPC format, permissions, stale capabilities, lifecycle/focus, round robin, 10000 coalesced moves, queue overflow/loss, 1000 teardown cycles; broker=%zu bytes.\n",sizeof b);
}
