#ifndef KEYBOARD_H
#define KEYBOARD_H 1

#include <stdbool.h>
#include <stdint.h>

#include <kernel/device.h>

void PS2_key_handler();
void keyboard_init(PS2_port_t port);
uint8_t keycode_to_unicode(uint8_t keycode);
uint16_t scan_to_key();
uint8_t process_keycode(uint8_t keycode, bool released);

#endif