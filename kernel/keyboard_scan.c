#include <keyboard_core.h>
/* PS/2 translated set 1: physical keys and modifiers, no layout symbols. */
bool keyboard_scan_decode(struct keyboard_scan *s,uint8_t byte,struct key_event *out) {
    if(s->pause_bytes) { --s->pause_bytes; return false; }
    if(byte==0xe1) { s->pause_bytes=5; s->extended=false; return false; }
    if(byte==0xe0) { s->extended=true; return false; }
    /* 0xFE is also break for ABNT2's extra keypad key (0x7E).
     * Command ACK/RESEND replies are consumed before IRQ1 is enabled. */
    if(byte==0xfa) { s->extended=false; return false; }
    bool ext=s->extended,pressed=!(byte&0x80); uint8_t code=byte&0x7f; s->extended=false;
    if(!code || code==0x7f || (ext && (code==0x2a || code==0x36 || code==0x37))) return false;
    if(code==0x2a && !ext) s->left_shift=pressed;
    if(code==0x36 && !ext) s->right_shift=pressed;
    if(code==0x1d) { if(ext) s->right_ctrl=pressed; else s->left_ctrl=pressed; }
    if(code==0x38) { if(ext) s->right_alt=pressed; else s->left_alt=pressed; }
    if(code==0x3a && !ext) { if(pressed && !s->caps_held) s->caps=!s->caps; s->caps_held=pressed; }
    if(code==0x45 && !ext) { if(pressed && !s->num_held)s->num=!s->num;s->num_held=pressed; }
    if(code==0x46 && !ext) { if(pressed && !s->scroll_held)s->scroll=!s->scroll;s->scroll_held=pressed; }
    *out=(struct key_event){.keycode=code|(ext ? 0x100:0),.pressed=pressed,
        .modifiers=((s->left_shift || s->right_shift) ? KEY_SHIFT:0)|
        ((s->left_ctrl || s->right_ctrl) ? KEY_CTRL:0)|(s->left_alt ? KEY_ALT:0)|
        (s->right_alt ? KEY_ALTGR:0)|(s->caps ? KEY_CAPS:0)|(s->num ? KEY_NUM:0)|(s->scroll ? KEY_SCROLL:0)};
    return true;
}
