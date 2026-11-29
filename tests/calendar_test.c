#include <hal/calendar.h>
#include <hal/interrupts.h>
#include <fat32_internal.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t registers[128], selected;
static bool enabled = true, unstable;
hal_interrupt_state_t hal_interrupt_save(void) { bool old = enabled; enabled = false; return old ? 512:0; }
void hal_interrupt_restore(hal_interrupt_state_t state) { enabled = (state & 512) != 0; }
void outb(uint16_t port, uint8_t value) { assert(port == 0x70 && !enabled); selected = value; }
uint8_t inb(uint16_t port) {
    assert(port == 0x71 && !enabled);
    if (unstable && selected == 0) return registers[0]++;
    return registers[selected];
}
static void fixture(void) {
    memset(registers, 0, sizeof registers); unstable = false;
    registers[0] = 59; registers[2] = 58; registers[4] = 23;
    registers[7] = 29; registers[8] = 11; registers[9] = 26;
    registers[0x32] = 20; registers[11] = 6;
}
int main(void) {
    struct hal_calendar_time time = {2026,11,29,23,58,59};
    assert(hal_calendar_valid(&time) && !hal_calendar_valid(NULL));
    time = (struct hal_calendar_time){2000,2,29,0,0,0}; assert(hal_calendar_valid(&time));
    time.year = 1900; assert(!hal_calendar_valid(&time));
    time.year = 2100; assert(!hal_calendar_valid(&time));
    fixture(); assert(hal_calendar_read(&time) && enabled);
    assert(time.year == 2026 && time.month == 11 && time.day == 29 && time.hour == 23);
    uint16_t date, clock;
    assert(fat32_rtc(&date, &clock));
    assert(date == ((46u << 9) | (11u << 5) | 29u) && clock == ((23u << 11) | (58u << 5) | 29u));
    /* BCD in 12-hour mode, with PM and AM conversion. */
    registers[0] = 0x59; registers[2] = 0x58; registers[4] = 0x92;
    registers[7] = 0x29; registers[8] = 0x11; registers[9] = 0x26;
    registers[0x32] = 0x20; registers[11] = 0;
    assert(hal_calendar_read(&time) && time.hour == 12 && time.minute == 58);
    registers[4] = 0x12; assert(hal_calendar_read(&time) && time.hour == 0);
    registers[4] = 0x81; assert(hal_calendar_read(&time) && time.hour == 13);
    registers[0x32] = 0; assert(hal_calendar_read(&time) && time.year == 2026);
    fixture(); registers[8] = 2; assert(!hal_calendar_read(&time)); /* November day 29 is invalid in February. */
    fixture(); registers[9] = 100; assert(!hal_calendar_read(&time));
    fixture(); registers[0] = 60; assert(!hal_calendar_read(&time));
    fixture(); registers[10] = 128;
    time.year = 1234; date = 33; clock = 0;
    assert(!hal_calendar_read(&time) && time.year == 1234 && enabled);
    assert(!fat32_rtc(&date, &clock) && date == 33 && clock == 0);
    fixture(); unstable = true; assert(!hal_calendar_read(&time) && enabled);
    fixture(); enabled = false;
    assert(hal_calendar_read(&time) && !enabled);
    registers[9] = 79; registers[0x32] = 19;
    assert(hal_calendar_read(&time) && time.year == 1979 && !fat32_rtc(&date, &clock));
    registers[9] = 8; registers[0x32] = 21;
    assert(hal_calendar_read(&time) && time.year == 2108 && !fat32_rtc(&date, &clock));
    assert(!hal_calendar_read(NULL) && !fat32_rtc(NULL, &clock));
    puts("OK: CMOS binary/BCD, 12h/24h, stability/UIP, Gregorian dates, IRQ state and FAT timestamp fallback/range.");
}
