#define DESKTOP_APPEARANCE
#include <desktop_client.h>
#include <ui_style.h>
static bool received,edited;
static int saved_result=-1;static uint32_t current_duration=250;
static void translate(void) {
    (void)lg_title(&app,locale ? "Appearance":"Aparência");
    (void)lg_text(&app,1,locale ? "Appearance":"Aparência");
    (void)lg_text(&app,4,locale ? "Animate windows":"Animar janelas");
    (void)lg_text(&app,5,locale ? "Dock magnification":"Ampliação do Dock");
    (void)lg_text(&app,7,locale ? "Apply":"Aplicar");
    (void)lg_text(&app,9,locale ? "Make Nexus your own.":"Seu Nexus, do seu jeito.");
    (void)lg_text(&app,10,locale ? "Wallpaper":"Papel de parede");
    (void)lg_text(&app,11,"Dock");
    (void)lg_text(&app,12,locale ? "Motion":"Animações");
    (void)lg_text(&app,13,locale ? "Language":"Idioma");
    (void)lg_text(&app,14,locale ? "Duration":"Duração");
    (void)lg_text(&app,6,locale ? "100 ms\n250 ms\n500 ms\n1000 ms\nCurrent":"100 ms\n250 ms\n500 ms\n1000 ms\nAtual");
    if(saved_result>=0)(void)lg_text(&app,8,saved_result==0 ? (locale ? "Changes saved":"Alterações salvas"):(locale ? "Session only: not saved":"Só nesta sessão: não salvo"));
}
static void reply(const struct gui_message *m) {
    if(m->data[0]==DESKTOP_PREFS) {
        struct desktop_preferences p={(uint32_t)m->data[1],(uint32_t)m->data[2],(uint32_t)m->data[3],(uint32_t)m->data[4]};
        if(!desktop_preferences_valid(&p) || m->data[5]<0 || m->data[5]>1)return;
        locale=(uint32_t)m->data[5];current_duration=p.duration_ms;translate();
        if(!received)for(unsigned int i=2;i<=7;++i)(void)lg_enable(&app,i,true);
        if(!received || !edited) { (void)lg_value(&app,2,(int32_t)p.wallpaper,2);(void)lg_value(&app,3,(int32_t)locale,1);(void)lg_value(&app,4,(int32_t)p.animations,1);(void)lg_value(&app,5,(int32_t)p.magnify,1);(void)lg_value(&app,6,p.duration_ms==100 ? 0:p.duration_ms==250 ? 1:p.duration_ms==500 ? 2:p.duration_ms==1000 ? 3:4,4); }
        received=true;
    }
    if(m->data[0]==DESKTOP_RESULT) { for(unsigned int i=2;i<=7;++i)(void)lg_enable(&app,i,true);saved_result=m->data[1]<0 ? 1:m->data[1];translate();edited=false; }
}
static void action(const struct lg_event *e) {
    if(e->type==LG_CHANGE){edited=true;saved_result=-1;(void)lg_text(&app,8,locale ? "Unsaved changes":"Alterações pendentes");}
    if(e->type!=LG_ACTIVATE || e->widget!=7 || !received || awaiting_apply)return;
    const uint32_t duration[]={100,250,500,1000,current_duration};
    struct gui_message m={.minor=1,.opcode=GUI_REQUEST_DESKTOP,.bytes=64,.request_id=++app.sequence,.epoch=app.connection.epoch,.object=app.window};
    m.data[0]=DESKTOP_APPLY;m.data[1]=lg_get(&app,2)->value;m.data[2]=lg_get(&app,4)->value;m.data[3]=(int32_t)duration[(unsigned int)lg_get(&app,6)->value%5];m.data[4]=lg_get(&app,5)->value;m.data[5]=lg_get(&app,3)->value;
    saved_result=-1;int64_t r=desktop_apply(&m);if(!r)for(unsigned int i=2;i<=7;++i)(void)lg_enable(&app,i,false);
    (void)lg_text(&app,8,r ? (locale ? "Try again":"Tente novamente"):(locale ? "Saving...":"Salvando..."));
}
static struct gfx_rect shifted(struct gfx_rect r,uint32_t y){r.y-=(int32_t)y;return r;}
static bool appearance_paint(const struct lg_app *a,struct gfx_context *c,uint32_t y) {
    (void)gfx_clear(c,UI_WINDOW);
    /* Sections remain open, separated by rules rather than identical cards. */
    for(unsigned int line=0;line<3;++line)(void)gfx_fill_rect(c,(struct gfx_rect){24,174+(int32_t)line*80-(int32_t)y,400,1},UI_BORDER);
    for(uint32_t i=0;i<a->count;++i){const struct lg_widget *w=&a->widgets[i];if(!w->visible)continue;
        struct gfx_rect r=shifted(w->rect,y);uint32_t ink=w->enabled ? UI_TEXT:UI_MUTED;
        if(w->kind==LG_LABEL){ui_text(c,r,w->text,w->id==9 || w->id==8 || w->id==13 || w->id==14 ? UI_MUTED:ink,w->id==1 ? UI_HEADING:UI_BODY,false);continue;}
        enum lg_state state=lg_state(a,w->id);uint32_t bg=state==LG_HOVER ? 0xff363c45:state==LG_PRESSED ? 0xff444b55:UI_CONTROL;
        if(w->kind==LG_CHECKBOX){struct gfx_rect box={r.x,r.y+6,20,20};(void)gfx_round_rect(c,box,5,w->value ? UI_TEXT:bg,true,true);(void)gfx_round_rect(c,box,5,UI_METAL,false,true);
            if(w->value){(void)gfx_line(c,box.x+4,box.y+10,box.x+8,box.y+14,UI_WINDOW);(void)gfx_line(c,box.x+8,box.y+14,box.x+16,box.y+6,UI_WINDOW);}
            ui_text(c,(struct gfx_rect){r.x+32,r.y,r.width-32,r.height},w->text,ink,UI_BODY,false);
        }else{bool primary=w->id==7;(void)gfx_round_rect(c,r,8,primary && w->enabled ? UI_TEXT:bg,true,true);(void)gfx_round_rect(c,r,8,UI_BORDER,false,true);
            char choice[LG_TEXT];size_t at=0;unsigned int option=0;for(size_t j=0;w->text[j] && at<LG_TEXT-1;++j){if(w->text[j]=='\n'){if(option==(unsigned int)w->value)break;++option;}else if(w->kind!=LG_MENU || option==(unsigned int)w->value)choice[at++]=w->text[j];}choice[at]=0;
            ui_text(c,(struct gfx_rect){r.x+12,r.y,r.width-(primary ? 24:32),r.height},w->kind==LG_MENU ? choice:w->text,primary && w->enabled ? UI_WINDOW:ink,UI_BODY,primary);
            if(w->kind==LG_MENU){(void)gfx_line(c,r.x+(int32_t)r.width-20,r.y+14,r.x+(int32_t)r.width-16,r.y+18,UI_MUTED);(void)gfx_line(c,r.x+(int32_t)r.width-16,r.y+18,r.x+(int32_t)r.width-12,r.y+14,UI_MUTED);}
        }
        if(a->focused && a->focus==w->id)(void)gfx_round_rect(c,r,8,UI_METAL,false,true);
    }
    const struct lg_widget *menu=lg_get(a,a->menu);
    if(menu){unsigned int count=1;for(size_t j=0;menu->text[j];++j)if(menu->text[j]=='\n')++count;int32_t top=menu->rect.y+(int32_t)menu->rect.height;if(top+(int32_t)count*20>(int32_t)a->height)top=menu->rect.y-(int32_t)count*20;if(top<0)top=0;
        struct gfx_rect popup={menu->rect.x,top-(int32_t)y,menu->rect.width,count*20};(void)gfx_round_rect(c,popup,6,UI_CONTROL,true,true);(void)gfx_round_rect(c,popup,6,UI_METAL,false,true);
        char label[LG_TEXT];size_t at=0;unsigned int row=0;for(size_t j=0;;++j){char ch=menu->text[j];if(ch=='\n' || !ch){label[at]=0;struct gfx_rect r={popup.x+4,popup.y+(int32_t)row*20,popup.width-8,20};if(row==(unsigned int)menu->value)(void)gfx_fill_rect(c,r,0xff454c57);r.x+=4;r.width-=8;ui_text(c,r,label,UI_TEXT,UI_BODY,false);++row;at=0;if(!ch)break;}else if(at<LG_TEXT-1)label[at++]=ch;}
    }
    return true;
}
int elf_main(const uint64_t *stack) {
    if(!initialize(stack,"appearance"))return 10;
    if(!add(1,LG_LABEL,24,16,400,32,"Aparência") || !add(9,LG_LABEL,24,48,400,24,"Seu Nexus, do seu jeito.") ||
       !add(10,LG_LABEL,24,88,240,24,"Papel de parede") || !add(2,LG_MENU,24,124,184,32,"Nexus\nOrbit\nStrata") ||
       !add(13,LG_LABEL,232,88,192,24,"Idioma") || !add(3,LG_MENU,232,124,192,32,"Português\nEnglish") ||
       !add(11,LG_LABEL,24,188,400,24,"Dock") || !add(5,LG_CHECKBOX,24,216,400,32,"Ampliação do Dock") ||
       !add(12,LG_LABEL,24,268,400,24,"Animações") || !add(4,LG_CHECKBOX,24,296,224,32,"Animar janelas") ||
       !add(14,LG_LABEL,272,264,152,24,"Duração") || !add(6,LG_MENU,272,296,152,32,"100 ms\n250 ms\n500 ms\n1000 ms\nAtual") ||
       !add(8,LG_LABEL,24,352,276,32,"") || !add(7,LG_BUTTON,316,352,108,32,"Aplicar"))return 11;
    for(unsigned int i=2;i<=7;++i)(void)lg_enable(&app,i,false);
    if(lg_open(&app,"Aparência"))return 12;
    return run(reply,action,false);
}
