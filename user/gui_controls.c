#include <libgui_example.h>
static void action(const struct lg_event *e) {
    if (e->type==LG_ACTIVATE && e->widget==1) { (void)lg_value(&app,5,100,100);status("Controls: applied"); }
    if (e->type==LG_CHANGE && e->widget==3) status(e->value ? "Controls: checked":"Controls: unchecked");
    if (e->type==LG_CHANGE && e->widget==4) { (void)lg_value(&app,5,e->value,100);status("Controls: slider"); }
    if (e->type==LG_CHANGE && e->widget==6) status("Controls: menu");
    if (e->type==LG_CHANGE && e->widget==8) status("Controls: scroll");
    if (e->type==LG_ACTIVATE && e->widget==7) { (void)lg_dialog(&app,9,true);status("Controls: dialog"); }
    if (e->type==LG_ACTIVATE && e->widget==9) status("Controls: dismissed");
}
int elf_main(const uint64_t *stack) {
    if (!initialize(stack,"gui-controls")) return 10;
    if (!add(100,LG_PANEL,4,4,208,136,"") || !add(10,LG_LABEL,12,7,200,18,"Controles / Controls") ||
        !add(1,LG_BUTTON,12,32,84,24,"Aplicar") || !add(2,LG_BUTTON,104,32,94,24,"Inativo") ||
        !add(3,LG_CHECKBOX,12,62,180,20,"Ativar") || !add(4,LG_SLIDER,12,89,180,12,"") ||
        !add(5,LG_PROGRESS,12,106,180,8,"") || !add(6,LG_MENU,12,118,108,22,"Escuro\nMetal\nAzul") ||
        !add(7,LG_BUTTON,128,118,70,22,"Sobre") || !add(8,LG_SCROLLBAR,202,32,10,108,"") ||
        !add(9,LG_DIALOG,14,24,196,112,"NexusOS\nLibGUI 1.0\nControles em Ring 3")) return 11;
    (void)lg_enable(&app,2,false);(void)lg_value(&app,4,30,100);(void)lg_value(&app,5,30,100);(void)lg_focus(&app,1);
    int64_t opened=lg_open(&app,"Controls: ready");if (opened) return 100+(int)-opened;
    return run(action);
}
