#ifndef NEXUS_UTF8_H
#define NEXUS_UTF8_H
#include <stddef.h>
#include <stdint.h>
/* Decode: 0=incomplete prefix, otherwise consumed bytes. Malformed input
 * consumes one byte as U+FFFD; never accepts overlongs/surrogates/>U+10FFFF. */
size_t utf8_decode(const char *,size_t,uint32_t *);
size_t utf8_encode(uint32_t,char out[4]);
size_t utf8_next(const char *,size_t,size_t);
size_t utf8_prev(const char *,size_t);
size_t utf8_columns(const char *,size_t);
#endif
