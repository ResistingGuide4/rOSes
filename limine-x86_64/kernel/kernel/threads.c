#include <threads.h>

extern uintptr_t kernel_stack_top;
extern void switch_tasks(struct tcb *next_thread);
extern void kill_switch_tasks(struct tcb *next_thread);

struct tcb *threads;
struct tcb *current_task_TCB;

bool piti = false;

uint8_t used_threads = 0;

uint32_t high_pid = 0; // The highest pid that has been started

// Spinlock Setup
typedef struct {
    atomic_flag flag;
} spinlock_t;

spinlock_t thread_lock;

static void spinlock_init(spinlock_t *lock) {
    atomic_flag_clear(&lock->flag);
}

static void spinlock_lock(spinlock_t *lock) {
    while (atomic_flag_test_and_set_explicit(&lock->flag, memory_order_acquire)) {
        __builtin_ia32_pause();
    }
}

static void spinlock_unlock(spinlock_t *lock) {
    atomic_flag_clear_explicit(&lock->flag, memory_order_release);
}

// Pass NULL for cr3 if you want to create a new PML4. Returns the created thread's PID or -1 if invalid
int new_thread(uintptr_t start_addr, void *cr3, bool is_kernel, int pid) {
	asm volatile ("cli");

	if (high_pid == UINT32_MAX) {
		return -1;
	}

	spinlock_lock(&thread_lock);

	struct tcb *new = kmalloc(sizeof(struct tcb));
	if (new == NULL) {
		spinlock_unlock(&thread_lock);
		return -1;
	}
	uint64_t *new_stack = alloc_block(4, PTE_PRESENT(1) | PTE_RW(1) | PTE_GLOBAL(1), true);
	if (new_stack == NULL) {
		kfree(new);
		spinlock_unlock(&thread_lock);
		return -1;
	}
	uint64_t *new_cr3 = (is_kernel ? NULL : cr3);
	if (new_cr3 == NULL && !is_kernel) {
		new_cr3 = alloc_block(1, PTE_PRESENT(1) | PTE_RW(1) | PTE_GLOBAL(1), true);
		if (new_cr3 == NULL) {
			free_block(new_stack, 4, true);
			kfree(new);
			spinlock_unlock(&thread_lock);
			return -1;
		}
		uint64_t *kernel_pml4 = get_pml4();
		uint64_t *new_pml4 = new_cr3;
		for (size_t i = 256; i < 512; i++) {
			new_pml4[i] = kernel_pml4[i];
		}
	}

	struct mm_entry *new_vmm = (is_kernel ? NULL : kmalloc(sizeof(struct mm_entry) * VMM_MAX_SIZE));
	if (new_vmm == NULL && !is_kernel) {
		if (cr3 == NULL) {
			free_block(new_cr3, 1, true);
		}
		free_block(new_stack, 4, true);
		kfree(new);
		spinlock_unlock(&thread_lock);
		return -1;
	}
	if (!is_kernel) {
		new_vmm[0].addr = 0x1000;
		new_vmm[0].size = 0x7ffffffff;
	}

	new->esp0 = (uint8_t *)(new_stack + 0x800);
	new->esp = (uint8_t *)(new_stack + 0x7F9);
	new->cr3 = (is_kernel ? NULL : get_phys_addr(new_cr3));
	new->pml4 = new_cr3;
	new->pid = (pid == -1 ? ++high_pid : (uint32_t)pid);
	new->vmm_user_size = 1;
	new->vmm_user = new_vmm;

	if (high_pid < new->pid) {
		high_pid = new->pid;
	}

	new_stack[0x7FF] = (uint64_t)start_addr;
	new_stack[0x7FE] = 0;
	new_stack[0x7FD] = 0;
	new_stack[0x7FC] = 0;
	new_stack[0x7FB] = 0;
	new_stack[0x7FA] = 0;
	new_stack[0x7F9] = 0;

	new->next = threads;
	new->prev = threads->prev;

	new->next->prev = new;
	new->prev->next = new;
	
	threads = new;
	used_threads++;

	asm volatile ("sti");
	spinlock_unlock(&thread_lock);
	return (int)new->pid;
}

void kill_thread_ptr(struct tcb *thread) {
	if (thread->cr3 != NULL) {
		free_block(thread->pml4, 1, true);
	}
	free_block(thread->esp0 - 0x4000, 4, true);
	kfree(thread);
	if (threads == thread) {
		threads = threads->next;
	}
	used_threads--;
}

void kill_thread(uint32_t pid) {
	asm volatile ("cli");
	if (pid == 0) {
		return;
	}
	spinlock_lock(&thread_lock);

	struct tcb *thread = current_task_TCB->next;
	while (thread != current_task_TCB) {
		if (thread->pid == pid) {
			break;
		}
		thread = thread->next;
	}

	if (thread == current_task_TCB) {
		if (current_task_TCB->pid != pid) {
			spinlock_unlock(&thread_lock);
			return; // Made a loop around and didn't find a valid PID
		}
		thread->next->prev = thread->prev;
		thread->prev->next = thread->next;
		spinlock_unlock(&thread_lock);
		kill_switch_tasks(current_task_TCB->next); 
	}

	thread->next->prev = thread->prev;
	thread->prev->next = thread->next;
	spinlock_unlock(&thread_lock);

	kill_thread_ptr(thread);

	asm volatile ("sti");
}

void switch_thread(bool send_eoi) {
	asm volatile ("cli");
	spinlock_lock(&thread_lock);
	if (used_threads < 2) {
		if (send_eoi) {
			apic_eoi();
		}
		return;
	}
	piti = send_eoi;
	if (current_task_TCB->next->cr3 != NULL) {
		set_pml4(current_task_TCB->next->pml4);
		current_task_TCB->vmm_user_size = get_user_vmm_size();
		set_user_vmm(current_task_TCB->next->vmm_user, current_task_TCB->next->vmm_user_size);
	}
	spinlock_unlock(&thread_lock);
	switch_tasks(current_task_TCB->next);
}

void thread_init() {
	spinlock_init(&thread_lock);
	threads = kmalloc(sizeof(struct tcb));
	if (threads == NULL) {
		return;
	}
	asm volatile ("movq %%rsp, %0" : "=r"(threads->esp) : : "memory");
	threads->cr3 = threads->pml4 = NULL;
	threads->pid = 0;
	threads->esp0 = (uint8_t *)kernel_stack_top;
	threads->vmm_user = get_user_vmm();
	threads->vmm_user_size = get_user_vmm_size();

	threads->next = threads;
	threads->prev = threads;
	current_task_TCB = threads;

	used_threads = 1;
}