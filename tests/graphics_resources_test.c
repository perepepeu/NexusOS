#include <graphics_resources.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    uint8_t guarded[24*24*4+2];struct gfx_surface icon={guarded+1,sizeof guarded-2,24,24,96,GFX_ARGB8888};
    uint64_t signatures[GFX_ICON_COUNT]={0};
    for (enum gfx_icon i=0;i<GFX_ICON_COUNT;++i) {
        memset(guarded,0xa5,sizeof guarded);assert(gfx_icon_raster(i,0xffe8ebef,&icon));unsigned int ink=0;uint64_t hash=1469598103934665603ull;
        for (unsigned int n=1;n<sizeof guarded-1;++n) { hash^=guarded[n];hash*=1099511628211ull; }
        for (int y=0;y<24;++y) for (int x=0;x<24;++x) { uint32_t p;assert(gfx_get_pixel(&icon,x,y,&p));if (p>>24) ++ink; }
        assert(ink>10 && ink<300 && guarded[0]==0xa5 && guarded[sizeof guarded-1]==0xa5);
        for (unsigned int n=0;n<(unsigned int)i;++n) assert(signatures[n]!=hash);
        signatures[i]=hash;
    }
    assert(!gfx_icon_raster(GFX_ICON_COUNT,0xffffffff,&icon));
    assert(gfx_ui_font()==font_builtin());enum locale_id before=i18n_locale();
    for (enum gfx_ui_label i=0;i<GFX_UI_LABEL_COUNT;++i) for (enum locale_id locale=LOCALE_PT_BR;locale<=LOCALE_EN_US;++locale) {
        const char *label=gfx_ui_label(i,locale);assert(label && *label);struct gfx_text_metrics m;struct gfx_text_options o=gfx_text_defaults();assert(gfx_text_measure(gfx_ui_font(),&o,label,strlen(label),200,&m));
    }
    assert(i18n_locale()==before && !strcmp(gfx_ui_label(GFX_UI_CANCEL,LOCALE_PT_BR),"Cancelar") && !strcmp(gfx_ui_label(GFX_UI_CANCEL,LOCALE_EN_US),"Cancel"));
    assert(!gfx_ui_label(GFX_UI_LABEL_COUNT,LOCALE_PT_BR) && !gfx_ui_label(GFX_UI_OK,(enum locale_id)9));
    uint8_t pixels[100*40*4];struct gfx_surface target={pixels,sizeof pixels,100,40,400,GFX_ARGB8888};struct gfx_context c;assert(gfx_context_init(&c,&target));
    for (enum gfx_control kind=0;kind<GFX_CONTROL_COUNT;++kind) for (unsigned int flags=0;flags<32;++flags) {
        assert(gfx_clear(&c,0xff000000));assert(gfx_control_draw(&c,kind,(struct gfx_rect){0,0,100,40},flags,gfx_ui_font(),"OK",2));
    }
    assert(gfx_clear(&c,0xff000000));assert(gfx_control_draw(&c,GFX_CONTROL_BUTTON,(struct gfx_rect){10,5,60,28},0,gfx_ui_font(),NULL,0));uint32_t color;
    assert(gfx_get_pixel(&target,30,15,&color) && color==0xff272b32);
    assert(gfx_control_draw(&c,GFX_CONTROL_BUTTON,(struct gfx_rect){10,5,60,28},GFX_CONTROL_PRESSED,gfx_ui_font(),NULL,0));assert(gfx_get_pixel(&target,30,15,&color) && color==0xff14181e);
    assert(gfx_control_draw(&c,GFX_CONTROL_CHECKBOX,(struct gfx_rect){INT32_MIN,INT32_MAX,100,40},0,gfx_ui_font(),NULL,0));
    assert(!gfx_control_draw(&c,GFX_CONTROL_BUTTON,(struct gfx_rect){0,0,100,40},32,gfx_ui_font(),"OK",2));
    uint8_t before_pixels[sizeof pixels];memcpy(before_pixels,pixels,sizeof pixels);
    assert(!gfx_control_draw(&c,GFX_CONTROL_BUTTON,(struct gfx_rect){0,0,100,40},0,gfx_ui_font(),"\xc0",1));assert(!memcmp(before_pixels,pixels,sizeof pixels));
    puts("OK: 12 distinct original icons, paint-only control states, typography, clipping, invalid labels and pt-BR/en-US without locale changes.");
}
