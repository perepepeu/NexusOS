#ifndef NEXUS_SHELL_H
#define NEXUS_SHELL_H
#include <stdbool.h>
#include <stddef.h>
#include <i18n.h>
enum { SHELL_ARGC=16, SHELL_LINE=128 };
enum shell_group { SHELL_CORE,SHELL_VFS,SHELL_FAT,SHELL_UI };
struct shell_command { const char *name; enum shell_group group; unsigned int min,max; bool paths; enum message_id description,syntax,example,options; };
struct shell_words { unsigned int argc; char *argv[SHELL_ARGC]; bool quoted[SHELL_ARGC]; };
enum shell_parse_result { SHELL_PARSE_OK,SHELL_PARSE_QUOTES,SHELL_PARSE_ESCAPE,SHELL_PARSE_LIMIT };
enum shell_parse_result shell_parse(char *,struct shell_words *);
size_t shell_count(void);
const struct shell_command *shell_get(size_t);
const struct shell_command *shell_find(const char *);
bool shell_equal(const char *,const char *);
bool shell_join(const struct shell_words *,unsigned int,char *,size_t);
bool shell_help_requested(struct shell_words *);
#endif
