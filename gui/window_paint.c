#include <window_manager.h>
#include <graphics_resources.h>
#include <runtime.h>
bool wm_paint(const struct window_manager *m,struct gfx_context *context) {
    if (!m || !context || !gfx_surface_valid(&context->surface)) return false;
    for (unsigned int z=0;z<m->count;++z) {
        const struct wm_window *w=&m->windows[m->z[z]];if (w->state==WM_MINIMIZED) continue;
        bool active=w->id==m->focus;struct gfx_rect r=w->rect;struct gfx_context c=*context;
        if (!gfx_round_rect(&c,r,WM_RADIUS,active ? 0xff272b32:0xff1e2228,true,true)) return false;
        (void)gfx_round_rect(&c,r,WM_RADIUS,active ? 0xff8795a3:0xff4c535d,false,true);
        (void)gfx_line(&c,r.x+1,r.y+WM_TITLE_HEIGHT-1,r.x+(int32_t)r.width-2,r.y+WM_TITLE_HEIGHT-1,active ? 0xff64727e:0xff3b434d);
        const uint32_t ink=active ? 0xffe8ebef:0xff89919b;
        for (int i=0;i<3;++i) (void)gfx_circle(&c,r.x+18+i*22,r.y+14,8,active ? 0xff4c5662:0xff333a44,true,true);
        (void)gfx_line(&c,r.x+15,r.y+11,r.x+21,r.y+17,ink);(void)gfx_line(&c,r.x+21,r.y+11,r.x+15,r.y+17,ink);
        (void)gfx_line(&c,r.x+37,r.y+15,r.x+43,r.y+15,ink);
        (void)gfx_rect_outline(&c,(struct gfx_rect){r.x+59,r.y+11,7,6},ink);
        struct gfx_text_options text=gfx_text_defaults();text.style.foreground=ink;text.vertical=GFX_TEXT_MIDDLE;
        if (!gfx_text_draw(&c,(struct gfx_rect){r.x+80,r.y+1,r.width-90,26},gfx_ui_font(),&text,w->title,strlen(w->title),NULL)) return false;
        /* Content is supplied by a future compositor/application-surface layer.
         * This painter owns only decorations; it never borrows foreign pixels. */
    }
    return true;
}
