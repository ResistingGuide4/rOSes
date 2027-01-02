#include <ps2.h>

static inline void outb(uint16_t port, uint8_t val) {
    __asm__ volatile ( "outb %b0, %w1" : : "a"(val), "Nd"(port) : "memory");
}

static inline uint8_t inb(uint16_t port) {
    uint8_t ret;
    __asm__ volatile ( "inb %w1, %b0"
                   : "=a"(ret)
                   : "Nd"(port)
                   : "memory");
    return ret;
}

/*
    This table translates PS/2 Scan Set 1 into keycodes
    First 3 bits represent the row and last 5 bits represent the index in row of each key on the Dell Inspiron 1550 keyboard
    Codes for function key alternatives range from 0x13 - 0x1F (Includes Menu Key on R. Ctrl)
    Not Present Keys (Row 6): Scroll Lock, Prev. Track, Next Track, Multimedia Stop, WWW Home, Right GUI, Sleep, Wake, WWW Search, WWW Favorites, WWW Refresh, WWW Stop, WWW Forward, WWW Back, My Computer, Email, Media Select, Pause/Break
*/
uint8_t keycodes[] = {
    0x00, 0x00, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x40,
    0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x4B, 0x4C, 0x6C, 0xA0, 0x61, 0x62,
    0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x6B, 0x20, 0x80, 0x4D, 0x81, 0x82, 0x83, 0x84,
    0x85, 0x86, 0x87, 0x88, 0x89, 0x8A, 0x8B, 0x30, 0xA3, 0xA4, 0x60, 0x01, 0x02, 0x03, 0x04, 0x05,
    0x06, 0x07, 0x08, 0x09, 0x0A, 0x2E, 0xC0, 0x4E, 0x4F, 0x50, 0x31, 0x6D, 0x6E, 0x6F, 0x51, 0x8C,
    0x8D, 0x8E, 0xAD, 0xAE, 0x00, 0x00, 0x00, 0x0B, 0x0C, 0xC1, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0xC2, 0x00, 0x00, 0x8F, 0xA6, 0x00, 0x00, 0x13, 0x0F, 0x16, 0x00, 0xC3, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x1C, 0x00, 0x00, 0x00, 0x14, 0x00, 0x15, 0x00, 0xC4, 0x00, 0x00, 0x2F, 0x00,
    0x1C, 0xA5, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xD1, 0x00,
    0x1D, 0xA9, 0xA7, 0x00, 0xA8, 0x00, 0xAC, 0x00, 0x1E, 0xAA, 0xAB, 0x0D, 0x0E, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0xA2, 0xC5, 0x1F, 0x12, 0xC6, 0x00, 0x00, 0x00, 0xC7, 0x00, 0xC8, 0xC9,
    0xCA, 0xCB, 0xCC, 0xCD, 0xCE, 0xCF, 0xD0
};

void PS2_send_command(uint8_t val) {
    uint32_t timeout = 100000;

    while ((inb(PS2_STATUS) & 0x2) == 0x2) {
        if (--timeout == 0) {
            // TODO: Add timeout error here
            return;
        }
    }
    outb(PS2_COMMAND, val);
}

void PS2_send_byte(uint8_t val, PS2_port_t port) {
    uint32_t timeout = 100000;

    if (port == PS2_PORT_TWO) {
        PS2_send_command(0xD4);
    }

    while ((inb(PS2_STATUS) & 0x2) == 0x2) {
        if (--timeout == 0) {
            // TODO: Add timeout error here
            return;
        }
    }
    outb(PS2_DATA, val);
}

uint8_t PS2_recieve_byte() {
    uint32_t timeout = 100000;

    while ((inb(PS2_STATUS) & 0x1) == 0) {
        if (--timeout == 0) {
            return 0xFF;
        }
    }
    return inb(PS2_DATA);
}

static uint8_t extended = 0;

uint16_t PS2_scan_to_key() {
    uint8_t scan_code = inb(0x60);
    bool released = false; // Flag
    if ((scan_code & 0x80) == 0x80) {
        released = true;
    } else {
        released = false;
    }
    if (extended > 1) {
        extended--;
        return 0xFF;
    }
    if (extended == 0) {
        if (scan_code == 0xE1) {
            extended = 5;
            return 0xFF;
        } else if (scan_code == 0xE0) {
            extended = 1;
            return 0xFF;
        }
        scan_code &= ~0x80;
    } else if (extended == 1) {
        scan_code &= ~0x80;
        scan_code += 0x49;
        extended--;
    }
    
    return (uint16_t)released << 8 | (uint16_t)keycodes[scan_code];
}

void PS2_keypress_handler() {
	uint16_t keycode = PS2_scan_to_key();
	apic_eoi();
	keypress_handler(keycode);
}

void PS2_keyboard_init() {
    for (int i = 0; i < 3; i++) {
        PS2_send_byte(0xF0, PS2_PORT_ONE);
        PS2_send_byte(0x02, PS2_PORT_ONE); // Set Keyboard to Scan Code Two
        if (PS2_recieve_byte() == 0xFA) {
            break;
        }
    }
    for (int i = 0; i < 3; i++) {
        PS2_send_byte(0xED, PS2_PORT_ONE);
        PS2_send_byte(0x00, PS2_PORT_ONE); // Disable Lock Key Lights
        if (PS2_recieve_byte() == 0xFA) {
            break;
        }
    }
}

void PS2_keyboard_update_leds(uint8_t toggle_keys) {
    for (int i = 0; i < 3; i++) {
        PS2_send_byte(0xED, PS2_PORT_ONE);
        PS2_send_byte(toggle_keys, PS2_PORT_ONE);
        if (PS2_recieve_byte() == 0xFA) {
            break;
        }
    }
}

void PS2_isolate_keyboard() {
    PS2_send_command(0xA7);
}

void PS2_restore_devices() {
    PS2_send_command(0xAE);
    PS2_send_command(0xA8);
}