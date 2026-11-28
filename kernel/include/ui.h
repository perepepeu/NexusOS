#ifndef NEXUS_UI_H
#define NEXUS_UI_H
#include <shell.h>
#include <vfs.h>
void ui_write(const char *);
void ui_number(uint64_t);
void ui_error(const char *);
void ui_success(const char *);
const char *ui_vfs_error(enum vfs_error);
void ui_help(const struct shell_command *);
void ui_usage(const struct shell_command *);
void ui_command(const struct shell_words *);
void ui_scroll(int);
#endif
