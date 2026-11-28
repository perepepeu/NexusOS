#ifndef NEXUS_TERMINAL_VIEW_H
#define NEXUS_TERMINAL_VIEW_H
#include <stddef.h>
struct terminal_window { size_t start,end,caret_column; };
/* Format a display-only cwd. Never changes VFS state or the original path. */
size_t terminal_prompt_format(const char *cwd,size_t columns,char *out,size_t capacity);
/* Cursor is a UTF-8 byte offset; result describes a single visible cell row. */
struct terminal_window terminal_line_window(const char *line,size_t cursor,size_t columns,size_t prefix_columns);
#endif
