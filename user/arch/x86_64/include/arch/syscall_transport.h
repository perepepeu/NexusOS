#ifndef NEXUS_USER_X86_SYSCALL_H
#define NEXUS_USER_X86_SYSCALL_H
#include <stdint.h>
static inline int64_t nexus_syscall3(uint64_t number, uint64_t a, uint64_t b, uint64_t c) {
    uint64_t result;
    __asm__ volatile ("int $0x80" : "=a"(result) : "0"(number), "D"(a), "S"(b), "d"(c) : "memory", "cc");
    return (int64_t)result;
}
__attribute__((noreturn)) static inline void nexus_user_exit_trap(void) {
    for (;;) __asm__ volatile ("ud2");
}
static inline int nexus_user_mode_valid(void) {
    uint16_t cs; __asm__ volatile ("mov %%cs, %0" : "=r"(cs)); return (cs & 3) == 3;
}
#endif
