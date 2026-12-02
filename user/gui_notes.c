#include <libgui_example.h>
#include <runtime.h>
static void action(const struct lg_event *e) {
    if (e->type==LG_CHANGE && e->widget==11) { const struct lg_widget *w=lg_get(&app,11);(void)lg_value(&app,15,(int32_t)strlen(w->text),LG_TEXT-1);status("Notes: edited"); }
    if (e->type==LG_ACTIVATE && e->widget==12) { (void)lg_text(&app,16,"Salvo / Saved");status("Notes: saved"); }
    if (e->type==LG_ACTIVATE && e->widget==13) { (void)lg_text(&app,11,"");(void)lg_value(&app,15,0,LG_TEXT-1);status("Notes: cleared"); }
    if (e->type==LG_CHANGE && e->widget==14) { (void)lg_enable(&app,11,!e->value);status(e->value ? "Notes: locked":"Notes: unlocked"); }
}
int elf_main(const uint64_t *stack) {
    if (!initialize(stack,"gui-notes")) return 10;
    if (!add(100,LG_PANEL,4,4,208,136,"") || !add(10,LG_LABEL,12,7,200,18,"Notas / Notes") ||
        !add(11,LG_TEXTBOX,12,32,184,26,"") || !add(12,LG_BUTTON,12,66,84,24,"Salvar") ||
        !add(13,LG_BUTTON,104,66,92,24,"Limpar") || !add(14,LG_CHECKBOX,12,92,194,20,"Somente leitura") ||
        !add(15,LG_PROGRESS,12,116,184,6,"") || !add(16,LG_LABEL,12,125,194,18,"UTF-8 / Unicode")) return 11;
    struct lg_theme t=lg_theme_dark();t.accent=0xff9ac8b0;(void)lg_set_theme(&app,&t);(void)lg_focus(&app,11);
    int64_t opened=lg_open(&app,"Notes: ready");if (opened) return 100+(int)-opened;
    return run(action);
}
