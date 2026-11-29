#ifndef NEXUS_USER_SYSCALL_TRANSPORT_H
#define NEXUS_USER_SYSCALL_TRANSPORT_H
#if defined(__x86_64__)
#include <arch/syscall_transport.h>
#else
#error "Userspace syscall transport is not implemented for this architecture"
#endif
#endif
