#include <settings.h>
#include <runtime.h>
#include <table.h>
void settings_defaults(struct terminal_settings *s) {
    *s=(struct terminal_settings){.layout=KEYBOARD_US,.locale=LOCALE_PT_BR,.style={0xdcebf5,0x101820,1,0,0}};
    s->desktop=desktop_defaults();
}
uint32_t settings_hash(const void *data,size_t bytes) {
    const unsigned char *p=data;uint32_t h=2166136261u;
    for(size_t i=0;i<bytes;++i)h=(h^p[i])*16777619u;
    return h;
}
static bool number(const char *p,uint64_t *value,unsigned int base) {
    if(!*p)return false;
    uint64_t out=0;
    for(;*p;++p) {
        unsigned int d=*p>='0' && *p<='9' ? (unsigned int)(*p-'0'):*p>='a' && *p<='f' ? (unsigned int)(*p-'a'+10):99;
        if(d>=base || out>(UINT64_MAX-d)/base)return false;
        out=out*base+d;
    }
    *value=out;return true;
}
bool settings_decode(struct terminal_settings *out,const char *text,size_t bytes) {
    static const char magic[]="NEXUS-CONFIG 1\n";
    if(!out || !text || bytes<sizeof magic || bytes>=2048 || memcmp(text,magic,sizeof magic-1) || text[bytes-1]!='\n')return false;
    for(size_t i=0;i<bytes;++i)if(!text[i] || text[i]=='\r')return false;
    char copy[2048];memcpy(copy,text,bytes);copy[bytes]=0;
    struct terminal_settings s;settings_defaults(&s);unsigned int seen=0;char *line=copy+sizeof magic-1;
    while(*line) {
        char *end=line;while(*end && *end!='\n')++end;if(!*end)return false;*end++=0;
        char *value=line;while(*value && *value!='=')++value;if(!*value)return false;*value++=0;
        unsigned int bit;uint64_t n;
        if(!strcmp(line,"layout")) { bit=1;if(!strcmp(value,"us"))s.layout=KEYBOARD_US;else if(!strcmp(value,"abnt2"))s.layout=KEYBOARD_ABNT2;else return false; }
        else if(!strcmp(line,"language")) { bit=2;if(!strcmp(value,"pt-BR"))s.locale=LOCALE_PT_BR;else if(!strcmp(value,"en-US"))s.locale=LOCALE_EN_US;else return false; }
        else if(!strcmp(line,"foreground")) { bit=4;if(strlen(value)!=6 || !number(value,&n,16))return false;s.style.foreground=(uint32_t)n; }
        else if(!strcmp(line,"background")) { bit=8;if(strlen(value)!=6 || !number(value,&n,16))return false;s.style.background=(uint32_t)n; }
        else if(!strcmp(line,"scale")) { bit=16;if(!number(value,&n,10) || n<1 || n>4)return false;s.style.scale=(unsigned int)n; }
        else if(!strcmp(line,"hspace")) { bit=32;if(!number(value,&n,10) || n>16)return false;s.style.hspace=(unsigned int)n; }
        else if(!strcmp(line,"vspace")) { bit=64;if(!number(value,&n,10) || n>16)return false;s.style.vspace=(unsigned int)n; }
        else if(!strcmp(line,"generation")) { bit=128;if(!number(value,&s.generation,10))return false; }
        else if(!strcmp(line,"font")) { bit=256;if(strlen(value)>=sizeof s.font_path)return false;strcpy(s.font_path,value); }
        else if(!strcmp(line,"font_hash")) { bit=512;if(strlen(value)!=8 || !number(value,&n,16))return false;s.font_hash=(uint32_t)n; }
        else if(!strcmp(line,"desktop_wallpaper")) { bit=1024;if(!number(value,&n,10) || n>2)return false;s.desktop.wallpaper=(uint32_t)n; }
        else if(!strcmp(line,"desktop_animations")) { bit=2048;if(!number(value,&n,10) || n>1)return false;s.desktop.animations=(uint32_t)n; }
        else if(!strcmp(line,"desktop_duration")) { bit=4096;if(!number(value,&n,10) || n>5000)return false;s.desktop.duration_ms=(uint32_t)n; }
        else if(!strcmp(line,"desktop_magnify")) { bit=8192;if(!number(value,&n,10) || n>1)return false;s.desktop.magnify=(uint32_t)n; }
        else if(!strcmp(line,"checksum")) {
            if((seen&1023)!=1023 || ((seen&15360)!=0 && (seen&15360)!=15360) || *end || strlen(value)!=8 || !number(value,&n,16))return false;
            if(settings_hash(text,(size_t)(line-copy))!=(uint32_t)n)return false;
            if(s.style.foreground==s.style.background)return false;
            *out=s;return true;
        } else return false;
        if(seen&bit)return false;
        seen|=bit;line=end;
    }
    return false;
}
struct writer { char *p;size_t n,capacity;bool failed; };
static void add(struct writer *w,const char *text) {
    size_t bytes=strlen(text);if(bytes>=w->capacity-w->n){w->failed=true;return;}
    memcpy(w->p+w->n,text,bytes);w->n+=bytes;w->p[w->n]=0;
}
static void decimal(struct writer *w,uint64_t value) { char n[21];text_u64(n,value);add(w,n);add(w,"\n"); }
static void hex(struct writer *w,uint32_t value,unsigned int digits) {
    const char alphabet[]="0123456789abcdef";char s[9];for(unsigned int i=0;i<digits;++i)s[i]=alphabet[(value>>((digits-i-1)*4))&15];s[digits]=0;add(w,s);add(w,"\n");
}
size_t settings_encode(const struct terminal_settings *s,char *out,size_t capacity) {
    if(!s || !out || !capacity)return 0;
    out[0]=0;
    if(!desktop_preferences_valid(&s->desktop))return 0;
    if((unsigned int)s->layout>KEYBOARD_ABNT2 || (unsigned int)s->locale>LOCALE_EN_US || !s->style.scale || s->style.scale>4 || s->style.hspace>16 || s->style.vspace>16 || s->style.foreground>0xffffff || s->style.background>0xffffff || s->style.foreground==s->style.background)return 0;
    for(size_t i=0;s->font_path[i];++i)if(i>=sizeof s->font_path-1 || (unsigned char)s->font_path[i]<32)return 0;
    struct writer w={out,0,capacity,false};add(&w,"NEXUS-CONFIG 1\nlayout=");add(&w,s->layout==KEYBOARD_US ? "us\n":"abnt2\n");
    add(&w,"language=");add(&w,s->locale==LOCALE_PT_BR ? "pt-BR\n":"en-US\n");
    add(&w,"foreground=");hex(&w,s->style.foreground,6);add(&w,"background=");hex(&w,s->style.background,6);
    add(&w,"scale=");decimal(&w,s->style.scale);add(&w,"hspace=");decimal(&w,s->style.hspace);add(&w,"vspace=");decimal(&w,s->style.vspace);
    add(&w,"generation=");decimal(&w,s->generation);add(&w,"font=");add(&w,s->font_path);add(&w,"\nfont_hash=");hex(&w,s->font_hash,8);
    struct desktop_preferences defaults=desktop_defaults();
    if(memcmp(&s->desktop,&defaults,sizeof defaults)) {
        add(&w,"desktop_wallpaper=");decimal(&w,s->desktop.wallpaper);
        add(&w,"desktop_animations=");decimal(&w,s->desktop.animations);
        add(&w,"desktop_duration=");decimal(&w,s->desktop.duration_ms);
        add(&w,"desktop_magnify=");decimal(&w,s->desktop.magnify);
    }
    uint32_t hash=settings_hash(out,w.n);add(&w,"checksum=");hex(&w,hash,8);
    if(w.failed){out[0]=0;return 0;}return w.n;
}
