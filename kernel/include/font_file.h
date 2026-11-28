#ifndef NEXUS_FONT_FILE_H
#define NEXUS_FONT_FILE_H
#include <font.h>
#include <renderer.h>
enum font_result font_load_file(const char *);
enum font_result font_load_validated(const char *,const struct text_style *,uint32_t);
enum font_result font_load_memory(const void *,size_t,const char *);
void font_use_builtin(void);
const void *font_file_data(size_t *);
const char *font_file_path(void);
#endif
