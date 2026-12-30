#include <keyboard.h>

uint8_t us_querty[] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    '`',  '1',  '2',  '3',  '4',  '5',  '6',  '7',  '8',  '9',  '0',  '-',  '=',  '\b', 0x00, '/',  '*',  '-',  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x09, 'q',  'w',  'e',  'r',  't',  'y',  'u',  'i',  'o',  'p',  '[',  ']',  '\\', '7',  '8',  '9',  '+',  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 'a',  's',  'd',  'f',  'g',  'h',  'j',  'k',  'l',  ';',  '\'', '\r', '4',  '5',  '6',  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 'z',  'x',  'c',  'v',  'b',  'n',  'm',  ',',  '.',  '/',  0x00, '1',  '2',  '3',  '\r', 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, ' ',  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, '0',  '.',  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

// Begins at unicode 0x28
uint8_t us_querty_shift[] = {
    '"', '(', ')', '+', '<', '_', '>', '?',
    ')', '!', '@', '#', '$', '%', '^', '&', '*', '(', ':', ':', '<', '=', '>', '?',
    '@', 'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm', 'n', 'o',
    'p', 'q', 'r', 's', 't', 'u', 'v', 'w', 'x', 'y', 'z', '{', '|', '}', '^', '_',
    '~', 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O',
    'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z', '[', '\\', ']', '~', 0x7f
};

static uint16_t keycode_stack[16];
static uint16_t *keycode_stack_top = keycode_stack - 1;

uint8_t press_keys = 0; // Bits: 0 - Reserved, 1 - L. Ctrl, 2 - L. Alt, 3 - L. Shift, 4 - R. Ctrl, 5 - R. Alt, 6 - R. Shift
uint8_t toggle_keys = 0; // Bits: 0 - Scroll Lock, 1 - Num Lock, 2 - Caps Lock

static inline uint8_t keycode_to_unicode(uint8_t keycode) {
    return us_querty[keycode];
}

void keyboard_update_leds() {
	PS2_keyboard_update_leds(toggle_keys);
}

void keyboard_init() {
	PS2_keyboard_init();
}

void keypress_handler() {
    uint16_t keycode = PS2_scan_to_key();
	apic_eoi();

    if (keycode == 0xFF) {
        return;
    }

	if (keycode_stack_top == keycode_stack + 15) {
		return;
	}

    keycode_stack_top++;
    *keycode_stack_top = keycode;
}

uint8_t process_keycode(uint8_t keycode, bool released) {
    uint8_t unicode = us_querty[keycode];
    if ((toggle_keys & 0x4) && unicode >= 0x61) {
        unicode = us_querty_shift[unicode - 0x28];
    }
    if ((press_keys & 0x8 || press_keys & 0x40) && unicode >= 0x28) {
        unicode = us_querty_shift[unicode - 0x28];
    }

    if ((press_keys & 0x2 || press_keys & 0x10)) {
        if (unicode >= 'a' && unicode <= '}') {
            unicode -= 0x20;
        }
        if (unicode >= 0x40 && unicode < 0x60) {
            unicode &= 0x1F;
        }
    }

    if (
        (toggle_keys & 0x2) == 0 && 
        keycode > 0x40 && keycode < 0xC0 && 
        /*Is it a keypad num*/(((unsigned)(0x12 - keycode/32 - keycode % 32) < 3) || (keycode == 0xAE))
    ) {
        unicode = 0;
    }

    if (released) {
        if (keycode == 0xA0) {
            press_keys &= ~0x2;
        } else if (keycode == 0xA3) {
            press_keys &= ~0x4;
        } else if (keycode == 0x80) {
            press_keys &= ~0x8;
        } else if (keycode == 0xA6) {
            press_keys &= ~0x10;
        } else if (keycode == 0xA5) {
            press_keys &= ~0x20;
        } else if (keycode == 0x8B) {
            press_keys &= ~0x40;
        }
    } else {
        if (keycode == 0xA0) {
            press_keys |= 0x2;
        } else if (keycode == 0xA3) {
            press_keys |= 0x4;
        } else if (keycode == 0x80) {
            press_keys |= 0x8;
        } else if (keycode == 0xA6) {
            press_keys |= 0x10;
        } else if (keycode == 0xA5) {
            press_keys |= 0x20;
        } else if (keycode == 0x8B) {
            press_keys |= 0x40;
        } else if (keycode == 0xC0) {
            toggle_keys ^= 0x1;
            keyboard_update_leds();
        } else if (keycode == 0x2E) {
            toggle_keys ^= 0x2;
            keyboard_update_leds();
        } else if (keycode == 0x60) {
            toggle_keys ^= 0x4;
            keyboard_update_leds();
        }
    }
    return unicode;
}

uint32_t keycode_handler(void) {
    while (true) {
        while (keycode_stack_top < keycode_stack) {
            switch_thread(false);
        }
        
        uint8_t keycode = (uint8_t)(*keycode_stack_top);
        bool released = (bool)((*keycode_stack_top) >> 8) & 0xFF;
        keycode_stack_top--;

        uint8_t unicode = process_keycode(keycode, released);
        
		/*
        if (keycode == 0x63 && (press_keys & 0x12) && (press_keys & 0x24)) {
            asm volatile ("int3");
            continue;
        }
		*/

        if (unicode != 0x0 && released == false) {
            printf("%c", unicode);
        }

        //return ((uint32_t)toggle_keys & 0x7) << 24 | ((uint32_t)press_keys & 0xFE) << 16 | ((uint32_t)released & 0x1) << 16 | ((uint32_t)unicode & 0xFF) << 8 | (uint32_t)keycode & 0xFF;
    }
}