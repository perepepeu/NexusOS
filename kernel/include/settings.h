#ifndef NEXUS_SETTINGS_H
#define NEXUS_SETTINGS_H
#include <keyboard.h>
#include <i18n.h>
#include <renderer.h>
#include <vfs.h>
#include <desktop_abi.h>
struct terminal_settings {
    enum keyboard_layout layout; enum locale_id locale;
    struct text_style style;
    uint64_t generation;
    uint32_t font_hash;
    char font_path[VFS_PATH_MAX];
    struct desktop_preferences desktop;
};
void settings_defaults(struct terminal_settings *);
uint32_t settings_hash(const void *,size_t);
bool settings_decode(struct terminal_settings *,const char *,size_t);
size_t settings_encode(const struct terminal_settings *,char *,size_t);
void settings_boot(void);
const struct terminal_settings *settings_current(void);
bool settings_bound(void);
bool settings_dirty(void);
enum vfs_error settings_save(const char *);
enum vfs_error settings_load(const char *);
enum vfs_error settings_changed(void);
void settings_reset(void);
enum vfs_error settings_desktop_update(const struct desktop_preferences *,enum locale_id);
#endif
