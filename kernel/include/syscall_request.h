#ifndef NEXUS_SYSCALL_REQUEST_H
#define NEXUS_SYSCALL_REQUEST_H
#include <stdint.h>
/* Internal service boundary, never a userspace wire structure. ABI v1 has
 * three arguments; decoding never interprets or dereferences user pointers. */
struct syscall_request { uint64_t number, arguments[3]; };
struct syscall_result { int64_t value; };
#endif
