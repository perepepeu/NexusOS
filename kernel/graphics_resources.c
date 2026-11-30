#include <graphics_resources.h>
const struct bitmap_font *gfx_ui_font(void) { return font_builtin(); }
const char *gfx_ui_label(enum gfx_ui_label label,enum locale_id locale) {
    static const enum message_id ids[]={M_GUI_OK,M_GUI_CANCEL,M_GUI_OPEN,M_GUI_CLOSE,M_GUI_BACK,M_GUI_NEXT,M_GUI_LOADING,M_GUI_RESOURCES};
    if ((unsigned int)label>=GFX_UI_LABEL_COUNT || (locale!=LOCALE_PT_BR && locale!=LOCALE_EN_US)) return NULL;
    return msg_locale(ids[label],locale);
}
bool gfx_icon_raster(enum gfx_icon icon,uint32_t color,const struct gfx_surface *surface) {
    if ((unsigned int)icon>=GFX_ICON_COUNT || !gfx_surface_valid(surface) || surface->width!=24 || surface->height!=24 ||
        (surface->format!=GFX_ARGB8888 && surface->format!=GFX_ABGR8888)) return false;
    struct gfx_context c;(void)gfx_context_init(&c,surface);(void)gfx_clear(&c,0);
    switch (icon) {
    case GFX_ICON_HOME:
        (void)gfx_line(&c,3,11,11,4,color);(void)gfx_line(&c,11,4,20,11,color);
        (void)gfx_rect_outline(&c,(struct gfx_rect){6,11,12,9},color);(void)gfx_rect_outline(&c,(struct gfx_rect){10,15,4,5},color);break;
    case GFX_ICON_FOLDER:
        (void)gfx_round_rect(&c,(struct gfx_rect){3,8,18,12},2,color,false,false);
        (void)gfx_line(&c,4,8,4,5,color);(void)gfx_line(&c,4,5,10,5,color);(void)gfx_line(&c,10,5,13,8,color);break;
    case GFX_ICON_FILE:
        (void)gfx_rect_outline(&c,(struct gfx_rect){6,3,12,18},color);(void)gfx_line(&c,13,3,13,8,color);
        (void)gfx_line(&c,13,8,17,8,color);(void)gfx_line(&c,9,12,14,12,color);(void)gfx_line(&c,9,16,14,16,color);break;
    case GFX_ICON_TERMINAL:
        (void)gfx_round_rect(&c,(struct gfx_rect){2,5,20,15},2,color,false,false);
        (void)gfx_line(&c,6,9,9,12,color);(void)gfx_line(&c,9,12,6,15,color);(void)gfx_line(&c,12,15,17,15,color);break;
    case GFX_ICON_SETTINGS:
        for (int i=0;i<3;++i) { (void)gfx_line(&c,4,6+i*6,20,6+i*6,color);(void)gfx_rect_outline(&c,(struct gfx_rect){i==1 ? 14:7,4+i*6,3,5},color); }break;
    case GFX_ICON_CLOSE:(void)gfx_line(&c,6,6,18,18,color);(void)gfx_line(&c,18,6,6,18,color);break;
    case GFX_ICON_CHECK:(void)gfx_line(&c,4,12,9,17,color);(void)gfx_line(&c,9,17,20,6,color);break;
    case GFX_ICON_BACK:(void)gfx_line(&c,15,5,8,12,color);(void)gfx_line(&c,8,12,15,19,color);break;
    case GFX_ICON_NEXT:(void)gfx_line(&c,8,5,15,12,color);(void)gfx_line(&c,15,12,8,19,color);break;
    case GFX_ICON_DOWN:(void)gfx_line(&c,5,8,12,15,color);(void)gfx_line(&c,12,15,19,8,color);break;
    case GFX_ICON_INFO:
        (void)gfx_circle(&c,12,12,9,color,false,true);(void)gfx_fill_rect(&c,(struct gfx_rect){11,11,2,6},color);
        (void)gfx_fill_rect(&c,(struct gfx_rect){11,7,2,2},color);break;
    case GFX_ICON_WARNING:
        (void)gfx_line(&c,12,3,2,20,color);(void)gfx_line(&c,2,20,22,20,color);(void)gfx_line(&c,22,20,12,3,color);
        (void)gfx_fill_rect(&c,(struct gfx_rect){11,9,2,5},color);(void)gfx_fill_rect(&c,(struct gfx_rect){11,16,2,2},color);break;
    default:return false;
    }
    return true;
}
bool gfx_icon_draw(struct gfx_context *context,enum gfx_icon icon,int32_t x,int32_t y,uint32_t color) {
    uint8_t pixels[24*24*4];struct gfx_surface sprite={pixels,sizeof pixels,24,24,96,GFX_ARGB8888};
    if (!gfx_icon_raster(icon,color,&sprite)) return false;
    return gfx_blit(context,x,y,&sprite,(struct gfx_rect){0,0,24,24},GFX_SOURCE_OVER);
}
bool gfx_control_draw(struct gfx_context *context,enum gfx_control kind,struct gfx_rect r,unsigned int flags,const struct bitmap_font *font,const char *label,size_t bytes) {
    if (!context || !gfx_surface_valid(&context->surface) || (unsigned int)kind>=GFX_CONTROL_COUNT || (flags&~31u) ||
        r.width>GFX_MAX_DIMENSION || r.height>GFX_MAX_DIMENSION || context->clip.x<0 || context->clip.y<0 ||
        (uint64_t)context->clip.x+context->clip.width>context->surface.width || (uint64_t)context->clip.y+context->clip.height>context->surface.height) return false;
    struct gfx_text_options text=gfx_text_defaults();struct gfx_text_metrics measured;
    text.horizontal=GFX_TEXT_CENTER;text.vertical=GFX_TEXT_MIDDLE;
    if (!gfx_text_measure(font,&text,label,bytes,r.width,&measured)) return false;
    int64_t x0=r.x>context->clip.x ? r.x:context->clip.x,y0=r.y>context->clip.y ? r.y:context->clip.y;
    int64_t x1=(int64_t)r.x+r.width<(int64_t)context->clip.x+context->clip.width ? (int64_t)r.x+r.width:(int64_t)context->clip.x+context->clip.width;
    int64_t y1=(int64_t)r.y+r.height<(int64_t)context->clip.y+context->clip.height ? (int64_t)r.y+r.height:(int64_t)context->clip.y+context->clip.height;
    if (x0>=x1 || y0>=y1) return true;
    struct gfx_context c=*context;(void)gfx_set_clip(&c,(struct gfx_rect){(int32_t)x0,(int32_t)y0,(uint32_t)(x1-x0),(uint32_t)(y1-y0)});
    bool disabled=flags&GFX_CONTROL_DISABLED,checked=flags&GFX_CONTROL_CHECKED;
    uint32_t fill=disabled ? 0xff1b1e23:(flags&GFX_CONTROL_PRESSED) ? 0xff14181e:(flags&GFX_CONTROL_HOVER) ? 0xff303741:0xff272b32;
    uint32_t ink=disabled ? 0xff727983:0xffe8ebef,border=(flags&GFX_CONTROL_FOCUSED) && !disabled ? 0xff80b8d9:0xff727983;
    if (kind==GFX_CONTROL_BUTTON) {
        (void)gfx_round_rect(&c,r,8,fill,true,true);(void)gfx_round_rect(&c,r,8,border,false,true);
        struct gfx_rect content={r.x+(r.width>12 ? 6:0),r.y,r.width>12 ? r.width-12:r.width,r.height};
        text.style.foreground=ink;return gfx_text_draw(&c,content,font,&text,label,bytes,NULL);
    }
    int32_t cx=(int32_t)((int64_t)r.x+r.width/2),cy=(int32_t)((int64_t)r.y+r.height/2);
    if (kind==GFX_CONTROL_CHECKBOX) {
        struct gfx_rect box={cx-7,cy-7,15,15};(void)gfx_round_rect(&c,box,3,fill,true,true);(void)gfx_round_rect(&c,box,3,border,false,true);
        if (checked) { (void)gfx_line(&c,cx-4,cy,cx-1,cy+3,ink);(void)gfx_line(&c,cx-1,cy+3,cx+5,cy-4,ink); }
    } else if (kind==GFX_CONTROL_RADIO) {
        (void)gfx_circle(&c,cx,cy,7,fill,true,true);(void)gfx_circle(&c,cx,cy,7,border,false,true);if (checked) (void)gfx_circle(&c,cx,cy,3,ink,true,true);
    } else {
        struct gfx_rect track={cx-15,cy-8,30,16};(void)gfx_round_rect(&c,track,8,checked && !disabled ? 0xff80b8d9:fill,true,true);
        (void)gfx_round_rect(&c,track,8,border,false,true);(void)gfx_circle(&c,cx+(checked ? 7:-7),cy,5,disabled ? border:0xffe8ebef,true,true);
    }
    return true;
}
