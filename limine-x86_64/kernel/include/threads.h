#ifndef THREADS_H
#define THREADS_H 1

#include <heap.h>
#include <stdbool.h>
#include <apic.h>

struct __attribute__((packed)) tcb {
    uint8_t *esp0;
    uint8_t *esp;
    uint64_t *cr3;
	struct tcb *prev;
	struct tcb *next;
};

struct tcb *new_thread(uintptr_t start_addr, void *cr3);
void kill_thread(struct tcb *thread);
void switch_thread(bool send_eoi);
void thread_init();

#endif