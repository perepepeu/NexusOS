#ifndef NEXUS_KEYBOARD_CORE_H
#define NEXUS_KEYBOARD_CORE_H
#include <keyboard.h>
struct keyboard_scan {
    bool left_shift,right_shift,left_ctrl,right_ctrl,left_alt,right_alt;
    bool caps,caps_held,extended;
    bool num,num_held,scroll,scroll_held;
    unsigned int pause_bytes;
};
struct keyboard_layout_state { enum keyboard_layout layout; uint32_t dead; };
struct keyboard_text { char bytes[8]; unsigned int position,length; };
bool keyboard_text_event(struct keyboard_text *,const struct key_event *);
bool keyboard_text_take(struct keyboard_text *,uint8_t *);
bool keyboard_scan_decode(struct keyboard_scan *,uint8_t,struct key_event *);
void keyboard_layout_apply(struct keyboard_layout_state *,struct key_event *);
#endif
