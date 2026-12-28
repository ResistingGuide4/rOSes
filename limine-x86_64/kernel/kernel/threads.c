#include <threads.h>

extern uintptr_t kernel_stack_top;
extern void switch_tasks(struct tcb *thread);

struct tcb *threads;
struct tcb *current_task_TCB;

bool piti = false;

uint8_t used_threads = 0;

// TODO: Swap out the vmm's pml4 and data structure when switching threads

// Pass NULL for cr3 if you want to create a new PML4
struct tcb *new_thread(uintptr_t start_addr, void *cr3) {
	asm volatile ("cli");

	struct tcb *new = kmalloc(sizeof(struct tcb));
	if (new == NULL) {
		return NULL;
	}
	uint64_t *new_stack = alloc_block(4, PTE_PRESENT(1) | PTE_RW(1) | PTE_GLOBAL(1), true);
	if (new_stack == NULL) {
		kfree(new);
		return NULL;
	}
	if (cr3 == NULL) {
		cr3 = alloc_block(1, PTE_PRESENT(1) | PTE_RW(1) | PTE_GLOBAL(1), true);
		if (cr3 == NULL) {
			free_block(new_stack, 4, true);
			kfree(new);
			return NULL;
		}
		uint64_t *kernel_pml4 = get_pml4();
		uint64_t *new_pml4 = cr3;
		for (size_t i = 256; i < 512; i++) {
			new_pml4[i] = kernel_pml4[i];
		}
	}
	new->esp0 = (uint8_t *)(new_stack + 0x800);
	new->esp = (uint8_t *)(new_stack + 0x7FA);
	new->cr3 = get_phys_addr(cr3);
	new_stack[0x800] = (uint64_t)start_addr;
	new_stack[0x7FF] = 0;
	new_stack[0x7FE] = 0;
	new_stack[0x7FD] = 0;
	new_stack[0x7FC] = 0;
	new_stack[0x7FB] = 0;
	new_stack[0x7FA] = 0;

	new->next = threads;
	new->prev = threads->prev;

	new->next->prev = new;
	new->prev->next = new;
	
	threads = new;
	used_threads++;

	asm volatile ("sti");
	return new;
}

void kill_thread(struct tcb *thread) {
	asm volatile ("cli");
	if (thread == current_task_TCB) {
		asm volatile ("sti");
		return;
	}
	thread->next->prev = thread->prev;
	thread->prev->next = thread->next;
	free_block(thread->esp0 - 0x4000, 4, true);
	kfree(thread);
	asm volatile ("sti");
}

void switch_thread(bool send_eoi) {
	if (used_threads < 2) {
		if (send_eoi) {
			apic_eoi();
		}
		return;
	}
	piti = send_eoi;
	switch_tasks(current_task_TCB->next);
}

void thread_init() {
	threads = kmalloc(sizeof(struct tcb));
	if (threads == NULL) {
		return;
	}
	asm volatile ("movq %%cr3, %0" : "=r"(threads->cr3) : : "memory");
	asm volatile ("movq %%rsp, %0" : "=r"(threads->esp) : : "memory");
	threads->esp0 = (uint8_t *)kernel_stack_top;

	threads->next = threads;
	threads->prev = threads;
	current_task_TCB = threads;

	used_threads = 1;
}