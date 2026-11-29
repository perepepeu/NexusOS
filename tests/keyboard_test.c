#include <keyboard_core.h>
#include <assert.h>
#include <stdio.h>
#include "keyboard_vectors.h"
static struct keyboard_scan scan;
static struct keyboard_layout_state layout;
static struct key_event key(unsigned int code) {
    struct key_event e;
    if(code&0x100) assert(!keyboard_scan_decode(&scan,0xe0,&e));
    assert(keyboard_scan_decode(&scan,code&255,&e)); keyboard_layout_apply(&layout,&e); return e;
}
static uint32_t tap(unsigned int code) { struct key_event e=key(code); assert(key(code|0x80).character==0); return e.character; }
int main(void) {
    unsigned int vectors=0;
    for(size_t i=0;i<sizeof keyboard_vectors/sizeof *keyboard_vectors;++i)
        for(unsigned int level=0;level<4;++level){
            struct keyboard_layout_state s={.layout=keyboard_vectors[i].layout};
            struct key_event e={.pressed=true,.keycode=keyboard_vectors[i].scan,.modifiers=(level&1 ? KEY_SHIFT:0)|(level&2 ? KEY_ALTGR:0)};
            keyboard_layout_apply(&s,&e);uint32_t expected=keyboard_vectors[i].levels[level];
            if(e.character!=(expected&0x80000000u ? 0:expected) || s.dead!=(expected&0x80000000u ? expected&0x7fffffffu:0)){
                fprintf(stderr,"layout=%u scan=%x level=%u expected=%x actual=%x dead=%x\n",s.layout,e.keycode,level,expected,e.character,s.dead);assert(0);
            }
            e.pressed=false;keyboard_layout_apply(&s,&e);assert(!e.character && !e.extra);++vectors;
        }
    assert(vectors==384);
    for(unsigned int l=0;l<2;++l)for(unsigned int num=0;num<2;++num)for(unsigned int shift=0;shift<2;++shift)
        for(unsigned int code=0x47;code<=0x53;++code){
            if(code==0x4a || code==0x4e)continue;
            struct keyboard_layout_state s={.layout=l};struct key_event e={.pressed=true,.keycode=code,.modifiers=(num ? KEY_NUM:0)|(shift ? KEY_SHIFT:0)};
            keyboard_layout_apply(&s,&e);
            if(num!=shift){static const char pad[]="789-456+1230.";assert(e.character==(uint32_t)(code==0x53 && l ? ',':pad[code-0x47]));}
            else assert(!e.character && e.action==(code==0x4c ? 0:code|0x100));
        }
    key(0x45);key(0x45);key(0xc5);assert(scan.num);tap(0x45);assert(!scan.num);
    key(0x46);key(0x46);key(0xc6);assert(scan.scroll);tap(0x46);assert(!scan.scroll);
    /* Every letter, with all Shift/Caps combinations, on both layouts. */
    for(size_t i=0;i<sizeof keyboard_vectors/sizeof *keyboard_vectors;++i){
        uint32_t lower=keyboard_vectors[i].levels[0],upper=keyboard_vectors[i].levels[1];
        if(!((lower>='a' && lower<='z') || lower==0xe7))continue;
        for(unsigned int caps=0;caps<2;++caps)for(unsigned int shift=0;shift<2;++shift){
            struct keyboard_layout_state s={.layout=keyboard_vectors[i].layout};
            struct key_event e={.pressed=true,.keycode=keyboard_vectors[i].scan,.modifiers=(caps ? KEY_CAPS:0)|(shift ? KEY_SHIFT:0)};
            keyboard_layout_apply(&s,&e);assert(e.character==(caps!=shift ? upper:lower));
        }
    }
    for(unsigned int l=0;l<2;++l){
        struct keyboard_layout_state s={.layout=l};
        const unsigned int codes[]={0xe,0xf,0x1c,0x11c,0x135,0x37,0x4a,0x4e,0x39};
        const uint32_t characters[]={'\b','\t','\n','\n','/','*','-','+',' '};
        for(size_t i=0;i<sizeof codes/sizeof *codes;++i){struct key_event e={.pressed=true,.keycode=codes[i]};keyboard_layout_apply(&s,&e);assert(e.character==characters[i]);}
    }
    printf("OK: %u independent layout vectors; numeric keypad, Num/Scroll Lock.\n",vectors);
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
