#include <hal/io.h>
#include <hal/selftest.h>

uint64_t irq_save(void) {
    uint64_t flags;
    __asm__ volatile ("pushfq; pop %0; cli" : "=r"(flags) : : "memory");
    return flags;
}
void irq_restore(uint64_t flags) {
    if (flags & (1u << 9)) __asm__ volatile ("sti" : : : "memory");
}

void outb(uint16_t port, uint8_t value) {
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}
uint8_t inb(uint16_t port) {
    uint8_t value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}
void outw(uint16_t port, uint16_t value) {
    __asm__ volatile ("outw %0, %1" : : "a"(value), "Nd"(port));
}
uint16_t inw(uint16_t port) {
    uint16_t value;
    __asm__ volatile ("inw %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}
void outl(uint16_t port, uint32_t value) {
    __asm__ volatile ("outl %0, %1" : : "a"(value), "Nd"(port));
}
uint32_t inl(uint16_t port) {
    uint32_t value;
    __asm__ volatile ("inl %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

bool hal_interrupts_enabled(void) {
    uint64_t flags; __asm__ volatile ("pushfq; pop %0" : "=r"(flags));
    return (flags & (1u << 9)) != 0;
}
void hal_cpu_relax(void) { __asm__ volatile ("pause" : : : "memory"); }
void hal_wait_interrupt(void) { __asm__ volatile ("hlt" : : : "memory"); }
void hal_enable_and_wait(void) { __asm__ volatile ("sti; hlt" : : : "memory"); }
void hal_test_read_byte(uint64_t address) {
    __asm__ volatile ("movb (%0), %%al" : : "r"(address) : "rax", "memory");
}
void hal_test_write_byte(uint64_t address) {
    __asm__ volatile ("movb $1, (%0)" : : "r"(address) : "memory");
}
