#ifndef NEXUS_UI_H
#define NEXUS_UI_H
#include <shell.h>
#include <vfs.h>
#include <elf64.h>
#include <fat32.h>
void ui_write(const char *);
void ui_number(uint64_t);
void ui_error(const char *);
void ui_success(const char *);
const char *ui_vfs_error(enum vfs_error);
const char *ui_elf_error(enum elf64_result);
const char *ui_fat_error(enum fat32_error);
void ui_help(const struct shell_command *);
void ui_usage(const struct shell_command *);
void ui_command(const struct shell_words *);
void ui_scroll(int);
void ui_apply_serial_colors(void);
#endif
