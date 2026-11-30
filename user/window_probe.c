#include <elf_runtime.h>
#include <gui_ipc.h>
#include <window_manager.h>
#include <runtime.h>
#define CHECK(c,n) do { if (!(c)) return (n); } while (0)
static struct window_manager portable;
static uint64_t next_request;
static struct gui_message make(uint16_t op,struct gui_connection c,uint64_t id) {
    return (struct gui_message){.minor=1,.opcode=op,.bytes=64,.request_id=++next_request,.epoch=c.epoch,.object=id};
}
static bool title(struct gui_connection c,uint64_t id,const char *text) {
    size_t bytes=strlen(text);
    for (size_t at=0;at<bytes;) {
        size_t count=bytes-at;if (count>16) count=16;struct gui_message m=make(GUI_REQUEST_TITLE_CHUNK,c,id);
        m.data[0]=(int32_t)at;m.data[1]=(int32_t)count;memcpy(&m.data[2],text+at,count);if (gui_send(c.handle,&m)) return false;at+=count;
    }
    struct gui_message m=make(GUI_REQUEST_TITLE_CHUNK,c,id);m.data[0]=(int32_t)bytes;return !gui_send(c.handle,&m);
}
int elf_main(const uint64_t *stack) {
    bool a=elf_start_valid(stack,"window-a");CHECK(a || elf_start_valid(stack,"window-b"),101);
    /* The same model is freestanding in Ring 3, without kernel/driver calls. */
    CHECK(wm_init(&portable,(struct gfx_rect){0,0,640,432}),102);
    CHECK(wm_create(&portable,1,1,(uint64_t)sys_getpid(),(struct gfx_rect){10,10,200,120},GFX_ICON_TERMINAL,"test",4),103);
    CHECK(!wm_apply(&portable,2,1,WM_CLOSE,0,0) && wm_apply(&portable,1,1,WM_CLOSE,0,0),104);
    struct gui_connection c;CHECK(!gui_open(&c),105);
    struct gui_message m=make(GUI_REQUEST_CREATE,c,0);m.data[0]=260;m.data[1]=180;CHECK(!gui_send(c.handle,&m),106);
    struct gui_packet p;CHECK(!gui_receive(c.handle,&p,2000) && p.message.opcode==GUI_EVENT_CREATED,107);uint64_t id=p.message.object;
    CHECK(title(c,id,a ? "Terminal — ação":"Arquivos — NexusOS"),108);
    m=make(GUI_REQUEST_ICON,c,id);m.data[0]=a ? GFX_ICON_TERMINAL:GFX_ICON_FOLDER;CHECK(!gui_send(c.handle,&m),109);
    m=make(GUI_REQUEST_CLOSE,c,id+1);CHECK(gui_send(c.handle,&m)==-USER_EACCES,110);
    bool changed=false;
    for (;;) {
        CHECK(!gui_receive(c.handle,&p,GUI_IPC_WAIT_FOREVER),111);
        if (p.message.opcode==GUI_EVENT_CLOSED) break;
        if (p.message.opcode==GUI_EVENT_KEY && p.message.data[5] && p.message.data[3]=='a') {
            CHECK(title(c,id,a ? "Terminal — tecla A":"Arquivos — tecla A"),112);changed=true;
        }
        if (p.message.opcode==GUI_EVENT_KEY && p.message.data[5] && p.message.data[3]=='q') {
            m=make(GUI_REQUEST_CLOSE,c,id);CHECK(!gui_send(c.handle,&m),113);
        }
    }
    CHECK(!gui_close(c.handle),114);
    /* Serial-only diagnostics are consumed by the preview supervisor; stdout
     * remains unused while the diagnostic owns the framebuffer. */
    (void)changed;return 0;
}
