#ifndef MEMORY_H
#define MEMORY_H 1

#include <limine.h>
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

struct mm_entry {
	uint64_t addr;
	uint64_t size; // In pages
};

#define PMM_MAX_SIZE 1024
#define VMM_MAX_SIZE 1024

#define PTE_PRESENT(x)  (x) // PTE Points to a Usable Memory Address
#define PTE_RW(x)       ((x) << 0x1) // 0 - Read Only            | 1 - Read/Write
#define PTE_US(x)       ((x) << 0x2) // 0 - Supervisor Only      | 1 - All Users
#define PTE_PWT(x)      ((x) << 0x3) // 0 - Write-Through        | 1 - Write-Back Caching
#define PTE_PCD(x)      ((x) << 0x4) // 0 - Enable Caching       | 1 - Disable Caching
#define PTE_ACCESSED(x) ((x) << 0x5) // 0 - Page wasn't Accessed | 1 - Page was accessed 
#define PTE_DIRTY(x)    ((x) << 0x6) // 0 - Page wasn't written  | 1 - Page was written to
#define PTE_PAT(x)      ((x) << 0x7) // If Set, PAT, PCD, and PWT will define the caching type
#define PTE_GLOBAL(x)   ((x) << 0x8) // If Set, page remains cached through cr3 swap

void mm_init(struct limine_memmap_response *mmap, struct limine_hhdm_response *hhdm, struct limine_executable_address_response *exec_address);
uint64_t *get_pml4();
void set_pml4(uint64_t *new_pml4);
void set_user_vmm(struct mm_entry *new_user_vmm, size_t new_size);
struct mm_entry *get_user_vmm();
size_t get_user_vmm_size();

void *alloc_block(size_t size, uint16_t flags, bool is_kernel);
int free_block(void *virt_addr, size_t size, bool is_kernel);

int map_page(void *virt_addr, void *phys_addr, uint16_t flags);
int unmap_page(void *virt_addr);
void *get_phys_addr(void *virt_addr);

void print_pmm();
void print_vmm();

#endif