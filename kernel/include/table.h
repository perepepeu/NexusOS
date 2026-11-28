#ifndef NEXUS_TABLE_H
#define NEXUS_TABLE_H
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
enum { TABLE_COLUMNS=8, TABLE_LINE=768 };
struct table_column { const char *heading; size_t width; bool right; };
struct text_table { struct table_column columns[TABLE_COLUMNS]; size_t count; };
void table_init(struct text_table *,const struct table_column *,size_t);
void table_measure(struct text_table *,size_t,const char *);
void table_fit(struct text_table *,size_t,size_t flexible_column);
/* UTF-8 cell widths; long fields end in an ellipsis. 0 means no complete row
 * fits the buffer; out is empty, never a partial UTF-8/partial table row. */
size_t table_format(const struct text_table *,const char *const *,char *,size_t);
void text_u64(char out[21],uint64_t);
void text_i64(char out[21],int64_t);
void text_hex(char out[19],uint64_t);
/* Kernel output wrappers, atomic per row on framebuffer + serial. */
void table_print(const struct text_table *,const char *const *);
void table_header(const struct text_table *);
#endif
