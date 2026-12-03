#include <desktop_client.h>
static void reply(const struct gui_message *m) {
    if(m->data[0]==DESKTOP_PREFS) { locale=(uint32_t)m->data[5];(void)lg_title(&app,locale ? "System info":"Informações"); }
    if(m->data[0]==DESKTOP_INFO) {
        numeric(2,locale ? "RAM total: ":"RAM total: ",(uint32_t)m->data[1]," MiB");
        numeric(3,locale ? "RAM free: ":"RAM livre: ",(uint32_t)m->data[2]," MiB");
        numeric(4,locale ? "Processes: ":"Processos: ",(uint32_t)m->data[3],"");
        numeric(5,locale ? "Uptime: ":"Tempo: ",(uint32_t)m->data[4]," s");
        numeric(6,"Desktop PID: ",(uint32_t)m->data[5],"");
    }
    if(m->data[0]==DESKTOP_CLOCK) {
        char clock[24]="RTC --:--:--";
        if(m->data[4]) { const char *prefix="RTC ";memcpy(clock,prefix,4);clock[4]=(char)('0'+m->data[1]/10);clock[5]=(char)('0'+m->data[1]%10);clock[6]=':';clock[7]=(char)('0'+m->data[2]/10);clock[8]=(char)('0'+m->data[2]%10);clock[9]=':';clock[10]=(char)('0'+m->data[3]/10);clock[11]=(char)('0'+m->data[3]%10);clock[12]=0; }
        if(strcmp(lg_get(&app,7)->text,clock))(void)lg_text(&app,7,clock);
    }
}
static void action(const struct lg_event *e) { (void)e; }
int elf_main(const uint64_t *stack) {
    if(!initialize(stack,"sysinfo"))return 10;
    if(!add(1,LG_LABEL,10,0,196,20,"NexusOS 0.5 + GUI") || !add(2,LG_LABEL,10,20,196,18,"RAM") || !add(3,LG_LABEL,10,38,196,18,"") || !add(4,LG_LABEL,10,56,196,18,"") || !add(5,LG_LABEL,10,74,196,18,"") || !add(6,LG_LABEL,10,92,196,18,"") || !add(7,LG_LABEL,10,110,196,20,"RTC --:--:--"))return 11;
    if(lg_open(&app,"Informações"))return 12;
    return run(reply,action,true);
}
