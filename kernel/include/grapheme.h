#ifndef NEXUS_GRAPHEME_H
#define NEXUS_GRAPHEME_H
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
struct grapheme_state { unsigned int previous,regional,indic; bool started,pictographic_extend,zwj_pictographic; };
bool grapheme_feed(struct grapheme_state *,uint32_t); /* true at a new cluster */
size_t grapheme_next(const char *,size_t,size_t);
size_t grapheme_prev(const char *,size_t);
size_t grapheme_columns(const char *,size_t);
bool unicode_mark(uint32_t);
unsigned int unicode_combining_class(uint32_t);
uint32_t unicode_compose(uint32_t,uint32_t);
#endif
