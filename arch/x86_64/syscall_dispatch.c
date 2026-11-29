#include <hal/time.h>
#include <arch/interrupt_frame.h>
#include <syscall.h>
#include <process.h>
#include <interrupts.h>
int64_t syscall_dispatch(struct address_space *space, const struct interrupt_frame *frame) {
    switch (frame->rax) {
        case USER_SYSCALL_EXIT: sys_exit(frame->rdi);
        case USER_SYSCALL_YIELD: return sys_yield();
        case USER_SYSCALL_GETPID: return sys_getpid();
        case USER_SYSCALL_GETTID: return (int64_t)thread_current_tid();
        case USER_SYSCALL_TICKS: return (int64_t)hal_time_ticks();
        case USER_SYSCALL_WRITE: return sys_write(space, frame->rdi, frame->rsi, frame->rdx);
        case USER_SYSCALL_READ: return sys_read(space, frame->rdi, frame->rsi, frame->rdx);
        case USER_SYSCALL_SLEEP: return sys_sleep(frame->rdi);
        case USER_SYSCALL_OPEN: return sys_open(space,frame->rdi,frame->rsi);
        case USER_SYSCALL_CLOSE: return sys_close(frame->rdi);
        case USER_SYSCALL_SEEK: return sys_seek(frame->rdi,(int64_t)frame->rsi,frame->rdx);
        case USER_SYSCALL_STAT: return sys_stat(space,frame->rdi,frame->rsi);
        case USER_SYSCALL_MKDIR: return sys_mkdir(space,frame->rdi);
        case USER_SYSCALL_UNLINK: return sys_unlink(space,frame->rdi,frame->rsi);
        case USER_SYSCALL_READDIR: return sys_readdir(space,frame->rdi,frame->rsi);
        case USER_SYSCALL_CHDIR: return sys_chdir(space,frame->rdi);
        case USER_SYSCALL_GETCWD: return sys_getcwd(space,frame->rdi,frame->rsi);
        case USER_SYSCALL_SYNC: return sys_sync(space,frame->rdi);
        default: return -USER_ENOSYS;
    }
}
