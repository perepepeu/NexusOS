#ifndef NEXUS_COMPLETION_H
#define NEXUS_COMPLETION_H
#include <stdbool.h>
#include <stddef.h>
#include <shell.h>
enum { COMPLETION_LIST=32 };
struct completion {
    size_t start,end,argument,matches,listed;
    char prefix[SHELL_LINE],common[SHELL_LINE],names[COMPLETION_LIST][SHELL_LINE];
};
bool completion_begin(struct completion *,const char *,size_t);
void completion_add(struct completion *,const char *);
bool completion_apply(const struct completion *,char *,size_t,size_t *);
#endif
