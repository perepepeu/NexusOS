#include <i18n.h>
#include <runtime.h>
#include <messages.inc>
static enum locale_id selected=LOCALE_PT_BR;
const char *msg_locale(enum message_id id,enum locale_id locale) {
    if((unsigned int)id>=MESSAGE_COUNT) return "[message unavailable]";
    if(locale==LOCALE_PT_BR && messages_pt[id]) return messages_pt[id];
    return messages_en[id] ? messages_en[id]:"[message unavailable]";
}
const char *msg(enum message_id id) { return msg_locale(id,selected); }
bool i18n_set(const char *name) {
    if(!strcmp(name,"pt-BR")) selected=LOCALE_PT_BR;
    else if(!strcmp(name,"en-US")) selected=LOCALE_EN_US;
    else return false;
    return true;
}
enum locale_id i18n_locale(void) { return selected; }
const char *i18n_name(void) { return selected==LOCALE_PT_BR ? "pt-BR":"en-US"; }
