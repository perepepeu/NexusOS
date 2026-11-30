#include <graphics_present_kernel.h>
#include <graphics_cursor.h>
#include <video.h>
#include <renderer.h>
#include <keyboard.h>
#include <serial.h>
#include <table.h>
#include <pmm.h>
#include <heap.h>
#include <vmm.h>
#include <process_resources.h>
#include <hal/time.h>
#include <hal/interrupts.h>
#include <runtime.h>
#include <panic.h>
static uint32_t background(unsigned int x,unsigned int y,bool alternate) {
    if (x>=16 && x<48 && y>=12 && y<36) return alternate ? 0xff505860:0xff39404a;
    return ((x/8+y/8)&1) ? 0xff1b1e23:0xff272b32;
}
static void value(const char *name,uint64_t v) { char out[21];text_u64(out,v);serial_write(name);serial_write(out); }
static void trace(const char *tag,const struct gfx_cursor *c,bool alternate,uint64_t frame) {
    uint64_t flags=hal_interrupt_save();serial_write(tag);
    value(" type=",c->shape);value(" visible=",c->visible);value(" x=",(uint32_t)c->x);value(" y=",(uint32_t)c->y);
    value(" buttons=",c->buttons);value(" hx=",c->hotspot_x);value(" hy=",c->hotspot_y);value(" phase=",c->phase);
    value(" scene=",alternate);value(" frame=",frame);serial_write("\n");hal_interrupt_restore(flags);
}
static void verify(const struct gfx_surface *display,const struct gfx_cursor *c,bool alternate) {
    uint8_t bytes[GFX_CURSOR_BYTES];struct gfx_surface sprite={bytes,sizeof bytes,24,24,96,GFX_ARGB8888};
    KASSERT(gfx_cursor_raster(c->shape,c->phase,&sprite));struct gfx_rect bounds=gfx_cursor_bounds(c);
    for (int y=0;y<48;++y) for (int x=0;x<64;++x) {
        uint32_t expected=background((unsigned int)x,(unsigned int)y,alternate),actual;
        int sx=x-bounds.x,sy=y-bounds.y;
        if (c->visible && sx>=0 && sy>=0 && sx<24 && sy<24) {
            uint32_t ink;KASSERT(gfx_get_pixel(&sprite,sx,sy,&ink));unsigned int a=ink>>24;
            uint32_t blended=0xff000000;
            for (unsigned int shift=0;shift<24;shift+=8) blended|=(((((ink>>shift)&255)*a+((expected>>shift)&255)*(255-a)+127)/255)<<shift);
            expected=blended;
        }
        KASSERT(gfx_get_pixel(display,x,y,&actual) && actual==expected);
    }
}
void cursor_selftest(const struct video_mode *mode) {
    KASSERT(mode && mode->surface.width>=64 && mode->surface.height>=48);
    struct mouse_info mouse;mouse_snapshot(&mouse);KASSERT(mouse.ready);
    struct pmm_stats before,after;pmm_get_stats(&before);struct heap_stats hb,ha;heap_get_stats(&hb);
    size_t resources=process_resource_count(process_current_pid());
    struct gfx_surface display;KASSERT(gfx_surface_from_text(&display,&mode->surface));display.width=64;display.height=48;
    uint8_t *saved=process_map_pages(3,VMM_WRITE);KASSERT(saved);
    for (size_t y=0;y<48;++y) memcpy(saved+y*256,display.pixels+y*display.pitch,256);
    struct gfx_present_kernel k={0};KASSERT(gfx_present_kernel_init(&k,&display,30)==GFX_PRESENT_OK);
    struct gfx_frame frame;KASSERT(gfx_frame_begin(&k.presenter,&frame)==GFX_PRESENT_OK);
    KASSERT(gfx_frame_region(&frame,(struct gfx_rect){0,0,64,48}));
    for (unsigned int y=0;y<48;y+=8) for (unsigned int x=0;x<64;x+=8)
        KASSERT(gfx_fill_rect(&frame.canvas,(struct gfx_rect){(int32_t)x,(int32_t)y,8,8},((x/8+y/8)&1) ? 0xff1b1e23:0xff272b32));
    KASSERT(gfx_fill_rect(&frame.canvas,(struct gfx_rect){16,12,32,24},background(16,12,false)));
    KASSERT(gfx_frame_end(&frame)==GFX_PRESENT_OK);
    uint64_t wait=0;KASSERT(gfx_present(&k.presenter,&wait)==GFX_PRESENT_OK);
    KASSERT(mouse_set_bounds(64,48));struct mouse_event event;while (mouse_read(&event)) {}
    struct mouse_info current;mouse_snapshot(&current);
    struct gfx_cursor c;KASSERT(gfx_present_cursor_snapshot(&k.presenter,&c)==GFX_PRESENT_OK);
    KASSERT(gfx_cursor_move(&c,current.x,current.y,current.buttons) && gfx_cursor_show(&c,true));
    KASSERT(gfx_present_cursor_update(&k.presenter,&c)==GFX_PRESENT_OK);
    KASSERT(gfx_present_kernel_wait(&k)==GFX_PRESENT_OK);KASSERT(gfx_present(&k.presenter,&wait)==GFX_PRESENT_OK);
    verify(&display,&c,false);trace("Cursor ready:",&c,false,2);
    uint64_t start=hal_time_ticks();bool done=false,alternate=false;
    while (!done && hal_time_ticks()-start<3000) {
        bool changed=false;
        while (mouse_read(&event)) { KASSERT(gfx_cursor_mouse(&c,&event));changed=true; }
        struct key_event key;
        while (keyboard_read(&key)) if (key.pressed) {
            if (key.keycode==0x58) done=true;
            else if (key.character>='1' && key.character<='7') { KASSERT(gfx_cursor_style(&c,(enum gfx_cursor_shape)(key.character-'1')));changed=true; }
            else if (key.character=='h') { KASSERT(gfx_cursor_show(&c,false));changed=true; }
            else if (key.character=='r') { KASSERT(gfx_cursor_show(&c,true));changed=true; }
            else if (key.character=='k') { KASSERT(gfx_cursor_hotspot(&c,0,0));changed=true; }
            else if (key.character=='d') { KASSERT(gfx_cursor_style(&c,c.shape));changed=true; }
            else if (key.character=='u') {
                alternate=!alternate;KASSERT(gfx_frame_begin(&k.presenter,&frame)==GFX_PRESENT_OK);
                KASSERT(gfx_frame_region(&frame,(struct gfx_rect){16,12,32,24}));
                KASSERT(gfx_fill_rect(&frame.canvas,(struct gfx_rect){16,12,32,24},background(16,12,alternate)));
                KASSERT(gfx_frame_end(&frame)==GFX_PRESENT_OK);changed=true;
            }
        }
        if (changed) KASSERT(gfx_present_cursor_update(&k.presenter,&c)==GFX_PRESENT_OK);
        enum gfx_present_result result=gfx_present(&k.presenter,&wait);
        if (result==GFX_PRESENT_OK || (changed && result==GFX_PRESENT_IDLE)) {
            KASSERT(gfx_present_cursor_snapshot(&k.presenter,&c)==GFX_PRESENT_OK);verify(&display,&c,alternate);
            struct gfx_present_stats stats;KASSERT(gfx_present_snapshot(&k.presenter,&stats)==GFX_PRESENT_OK);
            trace("Cursor state:",&c,alternate,stats.frames);
        } else KASSERT(result==GFX_PRESENT_IDLE || result==GFX_PRESENT_DEFERRED);
        if (!done) process_sleep(1); /* Dedicated test collector only, not a desktop worker. */
    }
    KASSERT(gfx_present_kernel_destroy(&k)==GFX_PRESENT_OK);
    for (size_t y=0;y<48;++y) { memcpy(display.pixels+y*display.pitch,saved+y*256,256);KASSERT(!memcmp(display.pixels+y*display.pitch,saved+y*256,256)); }
    KASSERT(process_resource_release(saved));KASSERT(mouse_set_bounds(mouse.width,mouse.height));
    pmm_get_stats(&after);heap_get_stats(&ha);
    KASSERT(before.allocated_pages==after.allocated_pages && before.free_pages==after.free_pages && hb.requested_bytes==ha.requested_bytes && hb.mapped_bytes==ha.mapped_bytes);
    KASSERT(resources==process_resource_count(process_current_pid()));
    uint64_t flags=hal_interrupt_save();serial_write("Cursor done: restored=1");value(" pmm_before=",before.allocated_pages);value(" pmm_after=",after.allocated_pages);
    value(" heap_before=",hb.requested_bytes);value(" heap_after=",ha.requested_bytes);serial_write("\n");hal_interrupt_restore(flags);
}
