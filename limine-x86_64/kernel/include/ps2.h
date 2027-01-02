#ifndef DEVICE_H
#define DEVICE_H 1

#include <stdint.h>
#include <stdbool.h>
#include <keyboard.h>
#include <apic.h>

#define PS2_DATA 0x60
#define PS2_STATUS 0x64
#define PS2_COMMAND 0x64

typedef enum {
    PS2_PORT_ONE = 1,
    PS2_PORT_TWO = 2
} PS2_port_t;

void PS2_keyboard_init();
void PS2_keyboard_update_leds(uint8_t toggle_keys);

#endif