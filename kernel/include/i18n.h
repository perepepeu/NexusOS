#ifndef NEXUS_I18N_H
#define NEXUS_I18N_H
#include <stdbool.h>
#include <messages.h>
enum locale_id { LOCALE_PT_BR, LOCALE_EN_US };
const char *msg(enum message_id);
const char *msg_locale(enum message_id,enum locale_id);
bool i18n_set(const char *);
enum locale_id i18n_locale(void);
const char *i18n_name(void);
#endif
