#include <ui_style.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t pixels[320*64*4+2];
int main(void){
    assert(ui_font_bytes()==58909 && ui_text_width("iii",14)<ui_text_width("WWW",14));
    assert(ui_text_width("Aparência",14)==ui_text_width("Apare\xcc\x82ncia",14));
    assert(ui_text_width("Configurações",20)>ui_text_width("Configurações",14));
    struct gfx_surface s={pixels+1,sizeof pixels-2,320,64,1280,GFX_ARGB8888};struct gfx_context c;assert(gfx_context_init(&c,&s));
    memset(pixels,0xa5,sizeof pixels);assert(gfx_clear(&c,UI_WINDOW));ui_text(&c,(struct gfx_rect){8,8,300,32},"Aparência / Português / English",UI_TEXT,14,false);
    bool blended=false;for(int y=8;y<40;++y)for(int x=8;x<308;++x){uint32_t p;assert(gfx_get_pixel(&s,x,y,&p));if(p!=UI_TEXT && p!=UI_WINDOW)blended=true;}assert(blended);
    assert(gfx_clear(&c,UI_BACKGROUND));assert(gfx_set_clip(&c,(struct gfx_rect){20,20,12,8}));ui_text(&c,(struct gfx_rect){-3,-4,320,64},"Árvore ação WWW",UI_TEXT,20,false);
    for(int y=0;y<64;++y)for(int x=0;x<320;++x)if(x<20 || x>=32 || y<20 || y>=28){uint32_t p;assert(gfx_get_pixel(&s,x,y,&p) && p==UI_BACKGROUND);}
    ui_text(&c,(struct gfx_rect){INT32_MIN,INT32_MIN,10,10},"á",UI_TEXT,14,false);
    assert(pixels[0]==0xa5 && pixels[sizeof pixels-1]==0xa5);puts("OK: alpha atlas bytes/proportional metrics/composed accents/blending/clip/negative coordinates/canaries.");
}
