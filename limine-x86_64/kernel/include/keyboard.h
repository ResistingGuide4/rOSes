#ifndef KEYBOARD_H
#define KEYBOARD_H 1

#include <stdbool.h>
#include <stdint.h>

#include <ps2.h>
#include <apic.h>
#include <threads.h>

uint32_t keycode_handler(void);
void keyboard_init();

#endif