#include <stdio.h>

#include <kernel/pmm.h>
#include <kernel/vmm.h>
#include <kernel/heap.h>

__attribute__((noreturn))
void kernel_main(void) {

	for (;;) {
		asm volatile ("hlt");
	}
}