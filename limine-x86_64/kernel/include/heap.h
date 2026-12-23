#ifndef HEAP_H
#define HEAP_H 1

#include <memory.h>
#include <stdio.h>

enum heap_status {
	HEAP_FREE = 0x0000000045455246,
	HEAP_USED = 0x0000000044455355,
};

struct heap_header {
	uint64_t size;
	struct heap_header *prev;
	struct heap_header *next;
	uint64_t status; // FREE or USED (reversed because of little-endian printing)
} __attribute__((packed));

void heap_init();
void *kmalloc(size_t size);
void kfree(void *addr);
void print_heap();

#endif