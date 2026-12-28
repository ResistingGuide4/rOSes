#include <heap.h>

struct heap_header *head;

void *kmalloc(size_t size) {
	size = (size + 15) / 16 * 16;
	struct heap_header *prev = NULL;
	struct heap_header *ptr = head;
	while (ptr != NULL && (ptr->size < size || ptr->status == HEAP_USED)) {
		prev = ptr;
		ptr = ptr->next;
	}
	if (ptr == NULL) {
		prev->next = alloc_block(1, PTE_PRESENT(1) | PTE_RW(1), true);
		if (prev->next == NULL) {
			return NULL;
		}
		prev->next->prev = prev;
		ptr = prev->next;
	}

	if (ptr->size <= size + sizeof(struct heap_header)) {
		ptr->status = HEAP_USED;
		return (uint8_t *)ptr + sizeof(struct heap_header);
	}

	// Reuse prev as a new header pointer
	prev = (struct heap_header *)((uint8_t *)ptr + size + sizeof(struct heap_header));

	prev->size = ptr->size - size - sizeof(struct heap_header);
	prev->status = HEAP_FREE;

	prev->next = ptr->next;
	if (prev->next != NULL) {
		prev->next->prev = prev;
	}

	ptr->next = prev;
	prev->prev = ptr;

	ptr->status = HEAP_USED;
	ptr->size = size;
	return (uint8_t *)ptr + sizeof(struct heap_header);
}

void kfree(void *addr) {
	struct heap_header *ptr = (struct heap_header *)((uint8_t *)addr - sizeof(struct heap_header));
	if (ptr->status != HEAP_USED) {
		return;
	}

	if (ptr->prev != NULL && ptr->prev->status == HEAP_FREE && (uint8_t *)ptr->prev + ptr->prev->size + sizeof(struct heap_header) == (uint8_t *)ptr) {
		ptr->prev->size += ptr->size + sizeof(struct heap_header);
		ptr->prev->next = ptr->next;
		if (ptr->next != NULL) {
			ptr->next->prev = ptr->prev;
		}

		ptr = ptr->prev;
	}
	if (ptr->next != NULL && ptr->next->status == HEAP_FREE && (uint8_t *)ptr + ptr->size + sizeof(struct heap_header) == (uint8_t *)ptr->next) {
		ptr->size += ptr->next->size + sizeof(struct heap_header);
		ptr->next = ptr->next->next;

		if (ptr->next != NULL) {
			ptr->next->prev = ptr;
		}
	}

	ptr->status = HEAP_FREE;
}

void print_heap() {
	struct heap_header *ptr = head;

	printf("Heap Entries:\n");
	printf("Note: Address field is of the block, not the header\n");
	while (ptr != NULL) {
		printf("Address: %X | Size: %X | Prev: %X | Next: %X | Status: %s\n", (uint64_t)ptr + sizeof(struct heap_header), ptr->size, (uintptr_t)ptr->prev, (uintptr_t)ptr->next, (unsigned char *)&(ptr->status));
		ptr = ptr->next;
	}
}

void heap_init() {
	head = alloc_block(16, PTE_PRESENT(1) | PTE_RW(1), true);

	if (head == NULL) {
		return;
	}

	head->size = 16 * 0x1000 - sizeof(struct heap_header);
	head->next = NULL;
	head->prev = NULL;
	head->status = HEAP_FREE;
}