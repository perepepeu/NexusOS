#include <desktop_client.h>
static bool received,edited;
static int saved_result=-1;static uint32_t current_duration=250;
static void translate(void) {
    (void)lg_title(&app,locale ? "Appearance":"Aparência");
    (void)lg_text(&app,1,locale ? "Appearance":"Aparência");
    (void)lg_text(&app,4,locale ? "Animations":"Animações");
    (void)lg_text(&app,5,locale ? "Dock magnification":"Ampliação do Dock");
    (void)lg_text(&app,7,locale ? "Apply":"Aplicar");
    if(saved_result>=0)(void)lg_text(&app,8,saved_result==0 ? (locale ? "Saved":"Salvo"):(locale ? "Not saved / no disk":"Não salvo / sem disco"));
}
static void reply(const struct gui_message *m) {
    if(m->data[0]==DESKTOP_PREFS) {
        struct desktop_preferences p={(uint32_t)m->data[1],(uint32_t)m->data[2],(uint32_t)m->data[3],(uint32_t)m->data[4]};
        if(!desktop_preferences_valid(&p) || m->data[5]<0 || m->data[5]>1)return;
        locale=(uint32_t)m->data[5];current_duration=p.duration_ms;translate();
        if(!received || !edited) { (void)lg_value(&app,2,(int32_t)p.wallpaper,2);(void)lg_value(&app,3,(int32_t)locale,1);(void)lg_value(&app,4,(int32_t)p.animations,1);(void)lg_value(&app,5,(int32_t)p.magnify,1);(void)lg_value(&app,6,p.duration_ms==100 ? 0:p.duration_ms==250 ? 1:p.duration_ms==500 ? 2:p.duration_ms==1000 ? 3:4,4); }
        received=true;
    }
    if(m->data[0]==DESKTOP_RESULT) { for(unsigned int i=2;i<=7;++i)(void)lg_enable(&app,i,true);saved_result=m->data[1]<0 ? 1:m->data[1];translate();edited=false; }
}
static void action(const struct lg_event *e) {
    if(e->type==LG_CHANGE)edited=true;
    if(e->type!=LG_ACTIVATE || e->widget!=7 || !received || awaiting_apply)return;
    const uint32_t duration[]={100,250,500,1000,current_duration};
    struct gui_message m={.minor=1,.opcode=GUI_REQUEST_DESKTOP,.bytes=64,.request_id=++app.sequence,.epoch=app.connection.epoch,.object=app.window};
    m.data[0]=DESKTOP_APPLY;m.data[1]=lg_get(&app,2)->value;m.data[2]=lg_get(&app,4)->value;m.data[3]=(int32_t)duration[(unsigned int)lg_get(&app,6)->value%5];m.data[4]=lg_get(&app,5)->value;m.data[5]=lg_get(&app,3)->value;
    int64_t r=desktop_apply(&m);if(!r)for(unsigned int i=2;i<=7;++i)(void)lg_enable(&app,i,false);
    (void)lg_text(&app,8,r ? (locale ? "Try again":"Tente novamente"):(locale ? "Saving...":"Salvando..."));
}
int elf_main(const uint64_t *stack) {
    if(!initialize(stack,"appearance"))return 10;
    if(!add(1,LG_LABEL,12,2,192,20,"Aparência") || !add(2,LG_MENU,12,26,94,22,"Nexus\nOrbit\nStrata") || !add(3,LG_MENU,112,26,92,22,"Português\nEnglish") || !add(4,LG_CHECKBOX,12,52,192,18,"Animações") || !add(5,LG_CHECKBOX,12,74,192,18,"Ampliação do Dock") || !add(6,LG_MENU,12,98,94,22,"100 ms\n250 ms\n500 ms\n1000 ms\nAtual") || !add(7,LG_BUTTON,112,98,92,22,"Aplicar") || !add(8,LG_LABEL,12,120,192,16,""))return 11;
    if(lg_open(&app,"Aparência"))return 12;
    return run(reply,action,false);
}
