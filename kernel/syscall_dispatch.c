#include <hal/time.h>
#include <syscall.h>
#include <process.h>
#include <gui_ipc.h>
#include <graphics_surfaces.h>
static int64_t dispatch(struct address_space *space, const struct syscall_request *request) {
    switch (request->number) {
        case USER_SYSCALL_EXIT: sys_exit(request->arguments[0]);
        case USER_SYSCALL_YIELD: return sys_yield();
        case USER_SYSCALL_GETPID: return sys_getpid();
        case USER_SYSCALL_GETTID: return (int64_t)thread_current_tid();
        case USER_SYSCALL_TICKS: return (int64_t)hal_time_ticks();
        case USER_SYSCALL_WRITE: return sys_write(space, request->arguments[0], request->arguments[1], request->arguments[2]);
        case USER_SYSCALL_READ: return sys_read(space, request->arguments[0], request->arguments[1], request->arguments[2]);
        case USER_SYSCALL_SLEEP: return sys_sleep(request->arguments[0]);
        case USER_SYSCALL_OPEN: return sys_open(space,request->arguments[0],request->arguments[1]);
        case USER_SYSCALL_CLOSE: return sys_close(request->arguments[0]);
        case USER_SYSCALL_SEEK: return sys_seek(request->arguments[0],(int64_t)request->arguments[1],request->arguments[2]);
        case USER_SYSCALL_STAT: return sys_stat(space,request->arguments[0],request->arguments[1]);
        case USER_SYSCALL_MKDIR: return sys_mkdir(space,request->arguments[0]);
        case USER_SYSCALL_UNLINK: return sys_unlink(space,request->arguments[0],request->arguments[1]);
        case USER_SYSCALL_READDIR: return sys_readdir(space,request->arguments[0],request->arguments[1]);
        case USER_SYSCALL_CHDIR: return sys_chdir(space,request->arguments[0]);
        case USER_SYSCALL_GETCWD: return sys_getcwd(space,request->arguments[0],request->arguments[1]);
        case USER_SYSCALL_SYNC: return sys_sync(space,request->arguments[0]);
        case USER_SYSCALL_GUI_OPEN: return sys_gui_open(space,request->arguments[0],request->arguments[1]);
        case USER_SYSCALL_GUI_SEND: return sys_gui_send(space,request->arguments[0],request->arguments[1],request->arguments[2]);
        case USER_SYSCALL_GUI_RECEIVE: return sys_gui_receive(space,request->arguments[0],request->arguments[1],request->arguments[2]);
        case USER_SYSCALL_GUI_CLOSE: return sys_gui_close(request->arguments[0]);
        case USER_SYSCALL_GUI_SURFACE: return sys_gui_surface(space,request->arguments[0],request->arguments[1],request->arguments[2]);
        default: return -USER_ENOSYS;
    }
}
struct syscall_result syscall_dispatch(struct address_space *space, const struct syscall_request *request) {
    return (struct syscall_result){request ? dispatch(space, request) : -USER_EINVAL};
}
