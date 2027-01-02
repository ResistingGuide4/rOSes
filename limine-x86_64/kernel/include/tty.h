#ifndef TTY_H
#define TTY_H 1

#include <stddef.h>
#include <stdint.h>

#define VGA_WIDTH 80
#define VGA_HEIGHT 25

#include <limine.h>

typedef struct {
    char text[VGA_WIDTH * VGA_HEIGHT];
	uint64_t colors[VGA_WIDTH * VGA_HEIGHT];
    uint8_t line_length[VGA_WIDTH];
    uint8_t row;
    uint8_t column;
	uint32_t fg_color;
	uint32_t bg_color;
} terminal_t;

void terminal_initialize(unsigned int pixel_x, unsigned int pixel_y, struct limine_framebuffer *framebuffer);
void terminal_putchar(char c);
void terminal_backspace(void);
void terminal_write(const char* data, size_t size);
void terminal_writestring(const char* data);
void terminal_scrollup(void);
void terminal_eval_unicode(uint8_t c);
void terminal_setcolor(uint8_t fr, uint8_t fg, uint8_t fb, uint8_t br, uint8_t bg, uint8_t bb);
void terminal_save(terminal_t *terminal);
void terminal_restore(terminal_t *terminal);
void terminal_clear();

#endif