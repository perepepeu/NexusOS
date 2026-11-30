#ifndef NEXUS_KEYBOARD_H
#define NEXUS_KEYBOARD_H
#include <stdbool.h>
#include <stdint.h>
#include <hal/device.h>
enum hal_device_error keyboard_driver_init(void);

enum key_modifier { KEY_SHIFT = 1, KEY_CTRL = 2, KEY_ALT = 4, KEY_CAPS = 8, KEY_ALTGR = 16, KEY_NUM=32, KEY_SCROLL=64 };
enum keyboard_layout { KEYBOARD_US, KEYBOARD_ABNT2 };
/* Keycode: scancode set 1 sem break bit, com bit 8 para prefixo E0. */
struct key_event {
    uint16_t keycode;
    uint16_t action; /* Logical navigation; keycode remains the physical key. */
    uint8_t modifiers;
    uint32_t character, extra; /* Unicode scalars; extra is dead-key fallback. */
    bool pressed;
};

bool keyboard_init(void);
bool keyboard_ready(void);
void keyboard_irq(void);
/* Shared PS/2 drain: may ready input waiters, never renders or switches context. */
void keyboard_poll(void);
bool keyboard_read(struct key_event *event);
void keyboard_wait(struct key_event *event);
unsigned int keyboard_dropped(void);
bool keyboard_set_layout(enum keyboard_layout);
enum keyboard_layout keyboard_get_layout(void);
const char *keyboard_layout_name(enum keyboard_layout);
void keyboard_cancel_composition(void);
bool keyboard_read_byte(uint8_t *);
void keyboard_wait_byte(uint8_t *);
#endif
