#ifndef THREADS_H
#define THREADS_H 1

#include <heap.h>
#include <stdbool.h>
#include <apic.h>
#include <stdatomic.h>

struct __attribute__((packed)) tcb {
    uint8_t *esp0;
    uint8_t *esp;
    uint64_t *cr3;
	uint64_t *pml4; // Virtual Address of cr3
	uint32_t pid;
	struct mm_entry *vmm_user;
	size_t vmm_user_size;
	struct tcb *prev;
	struct tcb *next;
};

int new_thread(uintptr_t start_addr, void *cr3, bool is_kernel, int pid);
void kill_thread(uint32_t pid);
void switch_thread(bool send_eoi);
void thread_init();

#endif