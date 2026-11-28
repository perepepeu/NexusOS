#include <keyboard_core.h>
#include <assert.h>
#include <stdio.h>
static struct keyboard_scan scan;
static struct keyboard_layout_state layout;
static struct key_event key(unsigned int code) {
    struct key_event e;
    if(code&0x100) assert(!keyboard_scan_decode(&scan,0xe0,&e));
    assert(keyboard_scan_decode(&scan,code&255,&e)); keyboard_layout_apply(&layout,&e); return e;
}
static uint32_t tap(unsigned int code) { struct key_event e=key(code); assert(key(code|0x80).character==0); return e.character; }
int main(void) {
    assert(tap(0x27)==';' && tap(0x1a)=='[');
    key(0x2a); key(0x36); key(0xaa); assert(tap(0x1e)=='A'); key(0xb6);
    key(0x3a); key(0x3a); key(0xba); assert(tap(0x1e)=='A');
    key(0x2a); assert(tap(0x1e)=='a' && tap(0x02)=='!'); key(0xaa); tap(0x3a);
    assert(key(0x148).keycode==0x148 && key(0x1c8).character==0);
    struct key_event e; assert(!keyboard_scan_decode(&scan,0xe0,&e)); assert(!keyboard_scan_decode(&scan,0x2a,&e));
    assert(!scan.left_shift && !keyboard_scan_decode(&scan,0xe1,&e));
    for(unsigned int i=0;i<5;++i) assert(!keyboard_scan_decode(&scan,0x1d,&e));
    assert(!scan.left_ctrl);
    layout=(struct keyboard_layout_state){.layout=KEYBOARD_ABNT2};
    assert(tap(0x27)==0xe7 && tap(0x56)=='\\' && tap(0x73)=='/' && tap(0x7e)==',');
    key(0x2a); assert(tap(0x27)==0xc7 && tap(0x56)=='|' && tap(0x73)=='?'); key(0xaa);
    tap(0x3a); assert(tap(0x27)==0xc7); key(0x2a); assert(tap(0x27)==0xe7); key(0xaa); tap(0x3a);
    assert(!tap(0x1a) && tap(0x1e)==0xe1);
    key(0x2a); assert(!tap(0x1a)); key(0xaa); assert(tap(0x12)==0xe8);
    assert(!tap(0x28) && tap(0x18)==0xf5);
    key(0x2a); assert(!tap(0x28)); key(0xaa); assert(tap(0x1e)==0xe2);
    key(0x2a); assert(!tap(0x07)); key(0xaa); assert(tap(0x16)==0xfc);
    assert(!tap(0x1a) && tap(0x39)==0xb4 && !tap(0x1a) && tap(0x1a)==0xb4);
    assert(!tap(0x28)); e=key(0x2d); key(0xad); assert(e.character=='~' && e.extra=='x');
    assert(!tap(0x1a) && !tap(0xe) && tap(0x1e)=='a');
    assert(!tap(0x1a)); tap(0x148); assert(tap(0x1e)=='a');
    assert(!tap(0x1a) && tap(0x1c)=='\n' && tap(0x1e)=='a');
    assert(!tap(0x1a)); key(0x1d); assert(tap(0x1e)=='a' && !layout.dead); key(0x9d);
    key(0x138); assert(tap(0x10)=='/' && tap(0x11)=='?' && tap(0x03)==0xb2 && tap(0x1b)==0xaa);
    key(0x2a); assert(tap(0x03)==0xbd); key(0xaa); key(0x1b8);
    assert(!(scan.right_alt || scan.left_alt));
    struct keyboard_text stream={0}; uint8_t byte;
    e=(struct key_event){.pressed=true,.character=0xe7,.extra=0x1f600};
    assert(keyboard_text_event(&stream,&e) && !keyboard_text_event(&stream,&e));
    const uint8_t expected[]={0xc3,0xa7,0xf0,0x9f,0x98,0x80};
    for(unsigned int i=0;i<sizeof expected;++i) assert(keyboard_text_take(&stream,&byte) && byte==expected[i]);
    assert(!keyboard_text_take(&stream,&byte));
    e.modifiers=KEY_CTRL; assert(!keyboard_text_event(&stream,&e));
    e.modifiers=KEY_ALT; assert(!keyboard_text_event(&stream,&e));
    e.modifiers=KEY_ALTGR; assert(keyboard_text_event(&stream,&e));
    /* All bytes/states stay bounded; release and extended sequences emit no text. */
    for(unsigned int i=0;i<65536;++i) if(keyboard_scan_decode(&scan,(uint8_t)(i*73),&e)) {
        keyboard_layout_apply(&layout,&e); assert(e.character<=0x10ffff && e.extra<=0x10ffff);
        if(!e.pressed) assert(!e.character && !e.extra);
    }
    puts("OK: scancodes, US/ABNT2, Shift/Caps, AltGr, cedilha, dead keys, fallback e cancelamento.");
}
