#include <keyboard_core.h>
#include <grapheme.h>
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
    [0x0c]={'-','_','\\',0xbf},[0x0d]={'=','+',0xa7,DEAD|0x2db},
    [0x10]={'q','Q','/','/'},[0x11]={'w','W','?','?'},
    [0x12]={'e','E',0xb0,0xb0},[0x13]={'r','R',0xae,0xae},
    [0x14]={'t','T',0x167,0x166},[0x15]={'y','Y',0x2190,0xa5},
    [0x16]={'u','U',0x2193,0x2191},[0x17]={'i','I',0x2192,0x131},
    [0x18]={'o','O',0xf8,0xd8},[0x19]={'p','P',0xfe,0xde},
    [0x1a]={DEAD|0xb4,DEAD|'`',0xb4,'`'},
    [0x1b]={'[','{',0xaa,DEAD|0xaf},[0x27]={0xe7,0xc7,DEAD|0xb4,DEAD|0x2dd},
    [0x1e]={'a','A',0xe6,0xc6},[0x1f]={'s','S',0xdf,0x1e9e},
    [0x20]={'d','D',0xf0,0xd0},[0x21]={'f','F',0x111,0xaa},
    [0x22]={'g','G',0x14b,0x14a},[0x23]={'h','H',0x127,0x126},
    [0x24]={'j','J',DEAD|0x309,DEAD|0x31b},[0x25]={'k','K',0x138,'&'},[0x26]={'l','L',0x142,0x141},
    [0x28]={DEAD|'~',DEAD|'^','~','^'},[0x29]={'\'','"',0xac,0xac},
    [0x2b]={']','}',0xba,0xba},[0x2c]={'z','Z',0xab,'<'},[0x2d]={'x','X',0xbb,'>'},[0x2e]={'c','C',0xa9,0xa9},
    [0x2f]={'v','V',0x201e,0x201a},[0x30]={'b','B',0x201c,0x2018},[0x31]={'n','N',0x201d,0x2019},
    [0x32]={'m','M',0xb5,0xb5},[0x33]={',','<',0x2022,0xd7},
    [0x34]={'.','>',0xb7,0xf7},[0x35]={';',':',DEAD|0x323,DEAD|0x2d9},
    [0x56]={'\\','|',DEAD|0x2c7,DEAD|0x2d8},[0x73]={'/','?',0xb0,0xbf},[0x7e]={',',',',',',','},
};
static uint32_t compose(uint32_t accent,uint32_t base) {
    static const uint32_t pairs[][2]={{0xb4,0x301},{'`',0x300},{'^',0x302},{'~',0x303},{0xa8,0x308},
        {0x2db,0x328},{0xaf,0x304},{0x2dd,0x30b},{0x2d9,0x307},{0x2c7,0x30c},{0x2d8,0x306}};
    uint32_t mark=accent;
    for(unsigned int i=0;i<sizeof pairs/sizeof *pairs;++i)if(pairs[i][0]==accent)mark=pairs[i][1];
    return unicode_compose(base,mark);
}
const char *keyboard_layout_name(enum keyboard_layout layout) { return layout==KEYBOARD_ABNT2 ? "ABNT2":"US"; }
void keyboard_layout_apply(struct keyboard_layout_state *s,struct key_event *e) {
    e->character=e->extra=0;e->action=e->keycode;
    if(!e->pressed) return;
    bool shift=e->modifiers&KEY_SHIFT,caps=e->modifiers&KEY_CAPS;
    uint32_t code=e->keycode,c=0;
    if(code>=0x47 && code<=0x53 && code!=0x4a && code!=0x4e){
        if(!!(e->modifiers&KEY_NUM)!=shift){
            static const char pad[]="789-456+1230.";c=(uint32_t)pad[code-0x47];
            if(code==0x53 && s->layout==KEYBOARD_ABNT2)c=',';
        }else e->action=code==0x4c ? 0:code|0x100;
        s->dead=0;e->character=c;return;
    }
    if(code<128) {
        c=normal[code];
        if(s->layout==KEYBOARD_ABNT2 && br[code][0]) {
            unsigned int level=(e->modifiers&KEY_ALTGR ? 2:0)+(shift ? 1:0);
            if(level<2 && ((br[code][0]>='a' && br[code][0]<='z') || br[code][0]==0xe7)) level=shift!=caps;
            if(level>=2 && caps){
                static const uint32_t case_pairs[][2]={{0x167,0x166},{0xf8,0xd8},{0xfe,0xde},{0xe6,0xc6},
                    {0xdf,0x1e9e},{0xf0,0xd0},{0x14b,0x14a},{0x127,0x126},{0x142,0x141}};
                for(unsigned int i=0;i<sizeof case_pairs/sizeof *case_pairs;++i)
                    if(br[code][2]==case_pairs[i][0] && br[code][3]==case_pairs[i][1])level=2+(shift!=caps);
            }
            c=br[code][level];
        } else if(e->modifiers&KEY_ALTGR) c=0;
        else if(c>='a' && c<='z') { if(shift!=caps) c-='a'-'A'; }
        else if(shift && shifted[code]) c=shifted[code];
    } else if(code==0x11c) c='\n'; else if(code==0x135) c='/';
    if((e->modifiers&(KEY_CTRL|KEY_ALT)) || (e->modifiers&KEY_ALTGR && s->layout==KEYBOARD_US)) {
        if(s->layout==KEYBOARD_US && e->modifiers&KEY_ALTGR){e->modifiers|=KEY_ALT;c=0;}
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
