#include <elf_runtime.h>
#include <gui_ipc.h>
#include <graphics_surfaces.h>
#include <graphics_text.h>
#include <runtime.h>
#define CHECK(c,n) do { if (!(c)) return (n); } while (0)
static uint8_t pixels[160*100*4];static uint64_t sequence;
static struct gui_message message(struct gui_connection c,uint16_t op,uint64_t object) { return (struct gui_message){.minor=1,.opcode=op,.bytes=64,.request_id=++sequence,.epoch=c.epoch,.object=object}; }
static bool title(struct gui_connection c,uint64_t id,const char *text) {
    size_t n=strlen(text);for (size_t at=0;at<n;) { size_t count=n-at;if (count>16) count=16;struct gui_message m=message(c,GUI_REQUEST_TITLE_CHUNK,id);m.data[0]=(int32_t)at;m.data[1]=(int32_t)count;memcpy(&m.data[2],text+at,count);if (gui_send(c.handle,&m)) return false;at+=count; }
    struct gui_message m=message(c,GUI_REQUEST_TITLE_CHUNK,id);m.data[0]=(int32_t)n;return !gui_send(c.handle,&m);
}
static void paint(bool a,unsigned int count) {
    struct gfx_surface s={pixels,sizeof pixels,160,100,640,GFX_ARGB8888};struct gfx_context c;(void)gfx_context_init(&c,&s);(void)gfx_clear(&c,0);
    (void)gfx_gradient(&c,(struct gfx_rect){0,0,160,100},a ? 0xff1b3f57:0xb0456944,a ? 0xff375364:0xb0223f36,true);
    struct gfx_text_options text=gfx_text_defaults();text.style.foreground=0xffe8ebef;
    const char *name=a ? "Aplicativo A":"Application B";(void)gfx_text_draw(&c,(struct gfx_rect){8,8,144,20},font_builtin(),&text,name,strlen(name),NULL);
    char frame[]="Frame 0";frame[6]=(char)('0'+count%10);(void)gfx_text_draw(&c,(struct gfx_rect){8,32,144,20},font_builtin(),&text,frame,7,NULL);
    (void)gfx_round_rect(&c,(struct gfx_rect){8,59,144,14},5,0x80000000,true,true);
    (void)gfx_round_rect(&c,(struct gfx_rect){10,61,24+(count%10)*11,10},4,0xff80b8d9,true,true);
    const char *footer=a ? "pixels em Ring 3":"independent pixels";(void)gfx_text_draw(&c,(struct gfx_rect){8,80,144,18},font_builtin(),&text,footer,strlen(footer),NULL);
}
static int64_t publish(uint64_t handle) {
    for (size_t at=0;at<sizeof pixels;) { size_t count=sizeof pixels-at;if (count>4096) count=4096;int64_t result=gui_surface_write(handle,at,pixels+at,(uint32_t)count);if (result) return result;at+=count; }
    for (unsigned int attempt=0;attempt<600;++attempt) { int64_t result=gui_surface_commit(handle);if (result>0) return result;if (result!=-USER_EBUSY && result!=-USER_EAGAIN) return result;(void)sys_sleep(10); }
    return -USER_ETIMEDOUT;
}
int elf_main(const uint64_t *stack) {
    bool a=elf_start_valid(stack,"compositor-a");CHECK(a || elf_start_valid(stack,"compositor-b"),101);
    struct gui_connection c;CHECK(!gui_open(&c),102);struct gui_message m=message(c,GUI_REQUEST_CREATE,0);m.data[0]=260;m.data[1]=180;CHECK(!gui_send(c.handle,&m),103);
    struct gui_packet p;CHECK(!gui_receive(c.handle,&p,2000) && p.message.opcode==GUI_EVENT_CREATED,104);uint64_t window=p.message.object;
    CHECK(title(c,window,a ? "Pixels A — NexusOS":"Pixels B — alpha"),105);
    m=message(c,GUI_REQUEST_ICON,window);m.data[0]=a ? 3:1;CHECK(!gui_send(c.handle,&m),106);
    CHECK(gui_surface_create(window,0,100)==-USER_EINVAL,107);CHECK(gui_surface_create(window+1,160,100)==-USER_EACCES,108);
    CHECK(nexus_syscall3(USER_SYSCALL_GUI_SURFACE,GUI_SURFACE_CREATE,0,64)==-USER_EFAULT,109);
    int64_t handle=gui_surface_create(window,160,100);CHECK(handle>0,110);
    CHECK(gui_surface_commit((uint64_t)handle)==-USER_EINVAL,111);
    CHECK(gui_surface_write((uint64_t)handle,0,(void *)(UINT64_MAX-16),64)==-USER_EFAULT,112);
    CHECK(gui_surface_write((uint64_t)handle+1,0,pixels,64)==-USER_EACCES,113);
    unsigned int count=1;paint(a,count);CHECK(publish((uint64_t)handle)>0,114);
    for (;;) {
        CHECK(!gui_receive(c.handle,&p,GUI_IPC_WAIT_FOREVER),115);
        if (p.message.opcode==GUI_EVENT_CLOSED) break;
        if (p.message.opcode==GUI_EVENT_KEY && p.message.data[5] && p.message.data[3]=='a') {
            paint(a,++count);int64_t result=publish((uint64_t)handle);if (result==-USER_EACCES) break;CHECK(result>0,116);
            CHECK(title(c,window,a ? "Pixels A — updated":"Pixels B — updated"),117);
        }
        if (p.message.opcode==GUI_EVENT_KEY && p.message.data[5] && p.message.data[3]=='q') { m=message(c,GUI_REQUEST_CLOSE,window);CHECK(!gui_send(c.handle,&m),118); }
    }
    int64_t destroyed=gui_surface_destroy((uint64_t)handle);CHECK(!destroyed || destroyed==-USER_EACCES,119);CHECK(!gui_close(c.handle),120);return 0;
}
