#ifndef NEXUS_HAL_SELFTEST_H
#define NEXUS_HAL_SELFTEST_H
#include <stdint.h>
/* Trusted kernel fault injection only; these operations may never return. */
void hal_test_read_byte(uint64_t address);
void hal_test_write_byte(uint64_t address);
void hal_boot_fault_tests(void);
#endif
