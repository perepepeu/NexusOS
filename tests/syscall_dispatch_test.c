#include <arch/syscall.h>
#include <syscall.h>
#include <process.h>
#include <gui_ipc.h>
#include <assert.h>
#include <setjmp.h>
#include <stdio.h>
#include <string.h>
static struct address_space *received_space;
static uint64_t received[3];
static int selected = -1;
static jmp_buf exiting;
static uint64_t exit_argument;
static int64_t record(int call, struct address_space *space, uint64_t a, uint64_t b, uint64_t c) {
    selected=call; received_space=space; received[0]=a; received[1]=b; received[2]=c; return -100-call;
}
int64_t sys_write(struct address_space *s,uint64_t a,uint64_t b,uint64_t c) { return record(5,s,a,b,c); }
int64_t sys_read(struct address_space *s,uint64_t a,uint64_t b,uint64_t c) { return record(6,s,a,b,c); }
int64_t sys_open(struct address_space *s,uint64_t a,uint64_t b) { return record(8,s,a,b,0); }
int64_t sys_close(uint64_t a) { return record(9,NULL,a,0,0); }
int64_t sys_seek(uint64_t a,int64_t b,uint64_t c) { return record(10,NULL,a,(uint64_t)b,c); }
int64_t sys_stat(struct address_space *s,uint64_t a,uint64_t b) { return record(11,s,a,b,0); }
int64_t sys_mkdir(struct address_space *s,uint64_t a) { return record(12,s,a,0,0); }
int64_t sys_unlink(struct address_space *s,uint64_t a,uint64_t b) { return record(13,s,a,b,0); }
int64_t sys_readdir(struct address_space *s,uint64_t a,uint64_t b) { return record(14,s,a,b,0); }
int64_t sys_chdir(struct address_space *s,uint64_t a) { return record(15,s,a,0,0); }
int64_t sys_getcwd(struct address_space *s,uint64_t a,uint64_t b) { return record(16,s,a,b,0); }
int64_t sys_sync(struct address_space *s,uint64_t a) { return record(17,s,a,0,0); }
int64_t sys_gui_open(struct address_space *s,uint64_t a,uint64_t b) { return record(18,s,a,b,0); }
int64_t sys_gui_send(struct address_space *s,uint64_t a,uint64_t b,uint64_t c) { return record(19,s,a,b,c); }
int64_t sys_gui_receive(struct address_space *s,uint64_t a,uint64_t b,uint64_t c) { return record(20,s,a,b,c); }
int64_t sys_gui_close(uint64_t a) { return record(21,NULL,a,0,0); }
int64_t sys_gui_surface(struct address_space *s,uint64_t a,uint64_t b,uint64_t c) { return record(22,s,a,b,c); }
int64_t sys_sleep(uint64_t a) { return record(7,NULL,a,0,0); }
int64_t sys_yield(void) { return record(1,NULL,0,0,0); }
int64_t sys_getpid(void) { return record(2,NULL,0,0,0); }
uint64_t thread_current_tid(void) { selected=3; return 0x123456789ull; }
uint64_t hal_time_ticks(void) { selected=4; return 0x23456789aull; }
__attribute__((noreturn)) void sys_exit(uint64_t status) { exit_argument=status; longjmp(exiting,1); }
int main(void) {
    _Static_assert(USER_SYSCALL_EXIT==0 && USER_SYSCALL_YIELD==1 && USER_SYSCALL_GETPID==2 &&
        USER_SYSCALL_GETTID==3 && USER_SYSCALL_TICKS==4 && USER_SYSCALL_WRITE==5 &&
        USER_SYSCALL_READ==6 && USER_SYSCALL_SLEEP==7 && USER_SYSCALL_OPEN==8 &&
        USER_SYSCALL_CLOSE==9 && USER_SYSCALL_SEEK==10 && USER_SYSCALL_STAT==11 &&
        USER_SYSCALL_MKDIR==12 && USER_SYSCALL_UNLINK==13 && USER_SYSCALL_READDIR==14 &&
        USER_SYSCALL_CHDIR==15 && USER_SYSCALL_GETCWD==16 && USER_SYSCALL_SYNC==17 && USER_SYSCALL_GUI_SURFACE==22 && USER_SYSCALL_COUNT==23,"ABI numbering");
    struct interrupt_frame frame, original;
    memset(&frame,0xa5,sizeof frame);
    frame.rax=USER_SYSCALL_SEEK; frame.rdi=0xfedcba9876543210ull; frame.rsi=UINT64_MAX-7; frame.rdx=2;
    original=frame;
    struct syscall_request request;
    x86_syscall_decode(&frame,&request);
    assert(!memcmp(&frame,&original,sizeof frame));
    assert(request.number==10 && request.arguments[0]==frame.rdi && request.arguments[1]==frame.rsi && request.arguments[2]==2);
    struct address_space space={0};
    static const unsigned int arity[23]={1,0,0,0,0,3,3,1,2,1,3,2,1,2,2,1,2,1,2,3,3,1,3};
    static const bool needs_space[23]={false,false,false,false,false,true,true,false,true,false,false,true,true,true,true,true,true,true,true,true,true,false,true};
    for (unsigned int call=1;call<USER_SYSCALL_COUNT;++call) {
        request.number=call; selected=-1; memset(received,0,sizeof received); received_space=NULL;
        struct syscall_result result=syscall_dispatch(&space,&request);
        assert(selected==(int)call);
        int64_t wanted=call==3 ? 0x123456789ll:call==4 ? 0x23456789all:-100-(int)call;
        assert(result.value==wanted);
        if (call==3 || call==4) continue;
        assert(received_space==(needs_space[call] ? &space:NULL));
        for (unsigned int i=0;i<3;++i) assert(received[i]==(i<arity[call] ? request.arguments[i]:0));
    }
    request.number=USER_SYSCALL_EXIT;
    if (!setjmp(exiting)) { (void)syscall_dispatch(&space,&request); assert(0); }
    assert(exit_argument==original.rdi);
    const uint64_t unknown[]={USER_SYSCALL_COUNT,UINT64_MAX,1ull<<32};
    for (unsigned int i=0;i<sizeof unknown/sizeof *unknown;++i) {
        request.number=unknown[i]; selected=-1;
        struct syscall_result result=syscall_dispatch(&space,&request);
        assert(result.value==-USER_ENOSYS && selected==-1);
        x86_syscall_encode(&frame,result);
        original.rax=(uint64_t)-USER_ENOSYS;
        assert(!memcmp(&frame,&original,sizeof frame));
    }
    assert(syscall_dispatch(&space,NULL).value==-USER_EINVAL);
    puts("OK: ABI v1 0..17 preserved, GUI extension 18..21, full arguments, signed results and preserved GPRs.");
}
