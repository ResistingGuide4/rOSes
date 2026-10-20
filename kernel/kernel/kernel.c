#include <stdio.h>

#include <kernel/pmm.h>
#include <kernel/vmm.h>
#include <kernel/heap.h>

void *terminal_phys __attribute__((__used__));

__attribute__((noreturn))
void kernel_main(void) {
	terminal_phys = get_physaddr((void *)0xC00B8000);

	printf("Kernel Finished\n");

	for (;;) {
		asm volatile ("hlt");
	}
}