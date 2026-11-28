#include <keyboard_core.h>
enum { DEAD=0x80000000u };
static const uint32_t normal[128]={
    [0x02]='1',[0x03]='2',[0x04]='3',[0x05]='4',[0x06]='5',[0x07]='6',
    [0x08]='7',[0x09]='8',[0x0a]='9',[0x0b]='0',[0x0c]='-',[0x0d]='=',
    [0x0e]='\b',[0x0f]='\t',[0x10]='q',[0x11]='w',[0x12]='e',[0x13]='r',
    [0x14]='t',[0x15]='y',[0x16]='u',[0x17]='i',[0x18]='o',[0x19]='p',
    [0x1a]='[',[0x1b]=']',[0x1c]='\n',[0x1e]='a',[0x1f]='s',[0x20]='d',
    [0x21]='f',[0x22]='g',[0x23]='h',[0x24]='j',[0x25]='k',[0x26]='l',
    [0x27]=';',[0x28]='\'',[0x29]='`',[0x2b]='\\',[0x2c]='z',[0x2d]='x',
    [0x2e]='c',[0x2f]='v',[0x30]='b',[0x31]='n',[0x32]='m',[0x33]=',',
    [0x34]='.',[0x35]='/',[0x37]='*',[0x39]=' ',[0x4a]='-',[0x4e]='+',[0x56]='\\',
};
static const uint32_t shifted[128]={
    [0x02]='!',[0x03]='@',[0x04]='#',[0x05]='$',[0x06]='%',[0x07]='^',
    [0x08]='&',[0x09]='*',[0x0a]='(',[0x0b]=')',[0x0c]='_',[0x0d]='+',
    [0x1a]='{',[0x1b]='}',[0x27]=':',[0x28]='"',[0x29]='~',[0x2b]='|',
    [0x33]='<',[0x34]='>',[0x35]='?',[0x56]='|',
};
/* ABNT2's ordinary/Shift keys and useful third/fourth levels, independent of
 * physical scan decoding. Values tagged DEAD are spacing accent identifiers. */
static const uint32_t br[128][4]={
    [0x02]={'1','!',0xb9,0xa1},[0x03]={'2','@',0xb2,0xbd},
    [0x04]={'3','#',0xb3,0xbe},[0x05]={'4','$',0xa3,0xbc},
    [0x06]={'5','%',0xa2,0x215c},[0x07]={'6',DEAD|0xa8,0xac,0xa8},
    [0x08]={'7','&','{',0x215e},[0x09]={'8','*','[',0x2122},
    [0x0a]={'9','(',']',0xb1},[0x0b]={'0',')','}',0xb0},
    [0x0c]={'-','_','\\',0xbf},[0x0d]={'=','+',0xa7,0x00a7},
    [0x10]={'q','Q','/','/'},[0x11]={'w','W','?','?'},
    [0x12]={'e','E',0xb0,0xb0},[0x13]={'r','R',0xae,0xae},
    [0x1a]={DEAD|0xb4,DEAD|'`',0xb4,'`'},
    [0x1b]={'[','{',0xaa,0xaa},[0x27]={0xe7,0xc7,DEAD|0xb4,DEAD|0xb4},
    [0x28]={DEAD|'~',DEAD|'^','~','^'},[0x29]={'\'','"',0xac,0xac},
    [0x2b]={']','}',0xba,0xba},[0x2e]={'c','C',0xa9,0xa9},
    [0x32]={'m','M',0xb5,0xb5},[0x33]={',','<',0x2022,0xd7},
    [0x34]={'.','>',0xb7,0xf7},[0x35]={';',':',0,0},
    [0x56]={'\\','|',0,0},[0x73]={'/','?',0xb0,0xbf},[0x7e]={',',',',',',','},
};
static uint32_t compose(uint32_t accent,uint32_t base) {
    static const struct { uint32_t accent; const char *bases; const uint32_t result[12]; } forms[]={
        {0xb4,"aAeEiIoOuUyY",{0xe1,0xc1,0xe9,0xc9,0xed,0xcd,0xf3,0xd3,0xfa,0xda,0xfd,0xdd}},
        {'`',"aAeEiIoOuU",{0xe0,0xc0,0xe8,0xc8,0xec,0xcc,0xf2,0xd2,0xf9,0xd9}},
        {'^',"aAeEiIoOuU",{0xe2,0xc2,0xea,0xca,0xee,0xce,0xf4,0xd4,0xfb,0xdb}},
        {'~',"aAnNoO",{0xe3,0xc3,0xf1,0xd1,0xf5,0xd5}},
        {0xa8,"aAeEiIoOuUyY",{0xe4,0xc4,0xeb,0xcb,0xef,0xcf,0xf6,0xd6,0xfc,0xdc,0xff,0x178}},
    };
    for(unsigned int i=0;i<sizeof forms/sizeof *forms;++i) if(forms[i].accent==accent)
        for(unsigned int j=0;forms[i].bases[j];++j) if((uint32_t)(unsigned char)forms[i].bases[j]==base) return forms[i].result[j];
    return 0;
}
const char *keyboard_layout_name(enum keyboard_layout layout) { return layout==KEYBOARD_ABNT2 ? "ABNT2":"US"; }
void keyboard_layout_apply(struct keyboard_layout_state *s,struct key_event *e) {
    e->character=e->extra=0; if(!e->pressed) return;
    bool shift=e->modifiers&KEY_SHIFT,caps=e->modifiers&KEY_CAPS;
    uint32_t code=e->keycode,c=0;
    if(code<128) {
        c=normal[code];
        if(s->layout==KEYBOARD_ABNT2 && br[code][0]) {
            unsigned int level=(e->modifiers&KEY_ALTGR ? 2:0)+(shift ? 1:0);
            if(level<2 && ((br[code][0]>='a' && br[code][0]<='z') || br[code][0]==0xe7)) level=shift!=caps;
            c=br[code][level];
        } else if(e->modifiers&KEY_ALTGR) c=0;
        else if(c>='a' && c<='z') { if(shift!=caps) c-='a'-'A'; }
        else if(shift && shifted[code]) c=shifted[code];
    } else if(code==0x11c) c='\n'; else if(code==0x135) c='/';
    if((e->modifiers&(KEY_CTRL|KEY_ALT)) || (e->modifiers&KEY_ALTGR && s->layout==KEYBOARD_US)) {
        s->dead=0; e->character=c&DEAD ? 0:c; return;
    }
    if(code==1 || code==0xe || c=='\n' || c=='\t' || (code>=0x147 && code<=0x153)) {
        bool cancel=s->dead && code==0xe; s->dead=0; if(cancel) return;
    }
    if(c&DEAD) {
        c&=~DEAD;
        if(s->dead==c) { e->character=c; s->dead=0; }
        else { e->character=s->dead; s->dead=c; }
        return;
    }
    if(!c) return;
    if(s->dead) {
        uint32_t accent=s->dead; s->dead=0;
        uint32_t combined=compose(accent,c);
        if(c==' ') c=accent;
        else if(combined) c=combined;
        else { e->character=accent; e->extra=c; return; }
    }
    e->character=c;
}
