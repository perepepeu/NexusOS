#include <keyboard_core.h>
#include <utf8.h>
bool keyboard_text_event(struct keyboard_text *s,const struct key_event *e) {
    if(s->position<s->length || !e->pressed || (e->modifiers&(KEY_CTRL|KEY_ALT))) return false;
    s->position=0; s->length=0;
    if(e->character) s->length=(unsigned int)utf8_encode(e->character,s->bytes);
    if(e->extra) s->length+=(unsigned int)utf8_encode(e->extra,s->bytes+s->length);
    return s->length!=0;
}
bool keyboard_text_take(struct keyboard_text *s,uint8_t *out) {
    if(s->position==s->length) return false;
    *out=(uint8_t)s->bytes[s->position++]; return true;
}
