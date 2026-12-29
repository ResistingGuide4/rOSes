#include <stdio.h>
#include <string.h>
#include <stdatomic.h>
#include <stdbool.h>

#include <memory.h>
#include <cpuid.h>

// TODO: Change Entries to Double-Linked List and make sure it can't fail without recovering incorrect pages or partially marking/mapping

#define PMM_MAX_SIZE 1024
#define VMM_MAX_SIZE 1024

struct mm_entry pmm_entries[PMM_MAX_SIZE];
size_t pmm_size = 0;
size_t phys_pages_left = 0;

struct mm_entry vmm_kernel_entries[VMM_MAX_SIZE];
size_t vmm_kernel_size = 0;
struct mm_entry vmm_user_storage[VMM_MAX_SIZE];
struct mm_entry *vmm_user_entries = vmm_user_storage;
size_t vmm_user_size = 0;
size_t virt_pages_left = 0;

size_t hhdm_offset;

extern char __text_start[];
extern char __text_end[];
extern char __rodata_start[];
extern char __rodata_end[];
extern char __data_start[];
extern char __data_end[];

__attribute__((aligned(4096)))
uint64_t pml4_storage[512];
uint64_t *pml4 = pml4_storage;

// Returns the master top level paging structure
uint64_t *get_pml4() {
	return pml4_storage;
}

void set_pml4(uint64_t *new_pml4) {
	pml4 = new_pml4;
}

struct mm_entry *get_user_vmm() {
	return vmm_user_entries;
}

size_t get_user_vmm_size() {
	return vmm_user_size;
}

void set_user_vmm(struct mm_entry *new_user_vmm, size_t new_size) {
	vmm_user_entries = new_user_vmm;
	vmm_user_size = new_size;
}

// Sort the selected entry list by Descending Size
static void shellSort(struct mm_entry *arr, size_t size) {
    int n = size;

    // Start with a large gap, then reduce it step by step
    for (int gap = n / 2; gap > 0; gap /= 2) {

        // Perform a "gapped" insertion sort for this gap size
        for (int i = gap; i < n; i++) {
            
            // Current element to be placed correctly
        	struct mm_entry temp = arr[i];  
            int j = i;

            // Shift elements that are greater than temp to make space
            while (j >= gap && arr[j - gap].size < temp.size) {
                arr[j] = arr[j - gap];
                j -= gap;
            }

            // Place temp in its correct location
            arr[j] = temp;
        }
    }
}

static inline uint64_t rdmsr(uint32_t msr) {
	uint32_t low, high;
	asm volatile ("rdmsr" : "=a"(low), "=d"(high) : "c"(msr));
	return ((uint64_t)high << 32) | low;
}

static inline void wrmsr(uint32_t msr, uint64_t value) {
	uint32_t low = (uint32_t)value;
	uint32_t high = (uint32_t)(value >> 32);
	asm volatile ("wrmsr" : : "c"(msr), "a"(low), "d"(high));
}

// Find (if exists) the mm_entry that is adjacent to the specified address and add the phys_addr to it
static size_t mark_adjacent(void *phys_addr) {
	for (size_t i = 0; i < pmm_size; i++) {
		if ((uint64_t)phys_addr == pmm_entries[i].addr + pmm_entries[i].size * 4096) {
			pmm_entries[i].size++;
			return i;
		} else if ((uint64_t)phys_addr == pmm_entries[i].addr - 4096) {
			pmm_entries[i].addr -= 4096;
			pmm_entries[i].size++;
			return i;
		}
	}
	return PMM_MAX_SIZE;
}

// Spinlock Setup
typedef struct {
    atomic_flag flag;
} spinlock_t;

spinlock_t vmm_lock;

void spinlock_init(spinlock_t *lock) {
    atomic_flag_clear(&lock->flag);
}

void spinlock_lock(spinlock_t *lock) {
    while (atomic_flag_test_and_set_explicit(&lock->flag, memory_order_acquire)) {
        __builtin_ia32_pause();
    }
}

void spinlock_unlock(spinlock_t *lock) {
    atomic_flag_clear_explicit(&lock->flag, memory_order_release);
}

// Allocate a Single Page
static void *alloc_page() {
	if (phys_pages_left == 0) {
		// TODO: Swap out to Disk
		return NULL;
	}

	uint8_t *return_addr = (uint8_t *)pmm_entries[pmm_size - 1].addr;
	pmm_entries[pmm_size - 1].size -= 1;
	if (pmm_entries[pmm_size - 1].size == 0) {
		pmm_size -= 1;
	} else {
		pmm_entries[pmm_size - 1].addr += 4096;
	}
	phys_pages_left--;
	memset(return_addr + hhdm_offset, '\0', 4096);

	return return_addr;
}

uint64_t *pt_mem;
size_t pd_mem = 0xFFFFFFFFFFFFFFFF;
// Map the virtual address using the structure stored in pml4
int map_page(void *virt_addr, void *phys_addr, uint16_t flags) {
	uint64_t *pt;
	unsigned long pt_index = (uint64_t)virt_addr >> 12 & 0x1FF;

	phys_addr = (void *)((uintptr_t)phys_addr & ~0xFFF);
    virt_addr = (void *)((uintptr_t)virt_addr & ~0xFFF);
	flags = flags & 0xFFF;

	if ((((size_t)virt_addr >> 21) & 0x7FFFFFF) == pd_mem) {
		pt = pt_mem;
	} else {
		unsigned long pml4_index = (uint64_t)virt_addr >> 39 & 0x1FF;
		unsigned long pdpt_index = (uint64_t)virt_addr >> 30 & 0x1FF;
		unsigned long pd_index = (uint64_t)virt_addr >> 21 & 0x1FF;

		if ((pml4[pml4_index] & 0x1) == 0) {
			pml4[pml4_index] = (uint64_t)alloc_page()| ((uint64_t)virt_addr >= 0xFFFFFFFF80000000 ? 0x3 : 0x7);
		}
		uint64_t *pdpt = (uint64_t *)((pml4[pml4_index] & ~0xFFFULL) + hhdm_offset);

		if ((pdpt[pdpt_index] & 0x1) == 0) {
			pdpt[pdpt_index] = (uint64_t)alloc_page()| ((uint64_t)virt_addr >= 0xFFFFFFFF80000000 ? 0x3 : 0x7);
		}
		uint64_t *pd = (uint64_t *)((pdpt[pdpt_index] & ~0xFFFULL) + hhdm_offset);

		if ((pd[pd_index] & 0x1) == 0) {
			pd[pd_index] = (uint64_t)alloc_page()| ((uint64_t)virt_addr >= 0xFFFFFFFF80000000 ? 0x3 : 0x7);
		}

		pt = (uint64_t *)((pd[pd_index] & ~0xFFFULL) + hhdm_offset);
	}

	if ((pt[pt_index] & 0x1) == 0x1) {
		pt[pt_index] &= ~0x1;
		asm volatile ("invlpg (%0)" : : "r"(virt_addr) : "memory");
		// TODO: Invalidate for other cores
	}

	pt[pt_index] = (uint64_t)phys_addr | flags;

	return 0;
}

// Unmap the virtual address using the structure stored in pml4
int unmap_page(void *virt_addr) {
	uint64_t *pt;
	unsigned long pt_index = (uint64_t)virt_addr >> 12 & 0x1FF;

	virt_addr = (void *)((uintptr_t)virt_addr & ~0xFFF);

	if ((((size_t)virt_addr >> 21) & 0x7FFFFFF) == pd_mem) {
		pt = pt_mem;
	} else {
		unsigned long pml4_index = (uint64_t)virt_addr >> 39 & 0x1FF;
		unsigned long pdpt_index = (uint64_t)virt_addr >> 30 & 0x1FF;
		unsigned long pd_index = (uint64_t)virt_addr >> 21 & 0x1FF;

		if ((pml4[pml4_index] & 0x1) == 0) {
			return 1;
		}
		uint64_t *pdpt = (uint64_t *)((pml4[pml4_index] & ~0xFFFULL) + hhdm_offset);

		if ((pdpt[pdpt_index] & 0x1) == 0) {
			return 1;
		}
		uint64_t *pd = (uint64_t *)((pdpt[pdpt_index] & ~0xFFFULL) + hhdm_offset);

		if ((pd[pd_index] & 0x1) == 0) {
			return 1;
		}

		pt = (uint64_t *)((pd[pd_index] & ~0xFFFULL) + hhdm_offset);
	}

	if ((pt[pt_index] & 0x1) == 0) {
		return 1;
	}

	pt[pt_index] = 0;
	asm volatile ("invlpg (%0)" : : "r"(virt_addr) : "memory");
	// TODO: Invalidate for other cores

	return 0;
}

// Unmap the virtual address using the structure stored in pml4
void *get_phys_addr(void *virt_addr) {
	uint64_t *pt;
	unsigned long pt_index = (uint64_t)virt_addr >> 12 & 0x1FF;

	virt_addr = (void *)((uintptr_t)virt_addr & ~0xFFF);

	if ((((size_t)virt_addr >> 21) & 0x7FFFFFF) == pd_mem) {
		pt = pt_mem;
	} else {
		unsigned long pml4_index = (uint64_t)virt_addr >> 39 & 0x1FF;
		unsigned long pdpt_index = (uint64_t)virt_addr >> 30 & 0x1FF;
		unsigned long pd_index = (uint64_t)virt_addr >> 21 & 0x1FF;

		if ((pml4[pml4_index] & 0x1) == 0) {
			return NULL;
		}
		uint64_t *pdpt = (uint64_t *)((pml4[pml4_index] & ~0xFFFULL) + hhdm_offset);

		if ((pdpt[pdpt_index] & 0x1) == 0) {
			return NULL;
		}
		uint64_t *pd = (uint64_t *)((pdpt[pdpt_index] & ~0xFFFULL) + hhdm_offset);

		if ((pd[pd_index] & 0x1) == 0) {
			return NULL;
		}

		pt = (uint64_t *)((pd[pd_index] & ~0xFFFULL) + hhdm_offset);
	}

	if ((pt[pt_index] & 0x1) == 0) {
		return NULL;
	}

	return (void *)(pt[pt_index] & ~0xFFF);
}

// 0 - Success | >0 - Failure
// Size is in pages
static int pmm_alloc_map(void *virt_addr, size_t size, uint16_t flags) {
	if (size > phys_pages_left) {
		// TODO: Swap out to Disk
		return 1;
	}

	size_t remaining_size = size;

	for (int i = pmm_size - 1; i >= 0; i--) {
		uintptr_t block_addr = pmm_entries[i].addr;
		size_t sub_size = pmm_entries[i].size > remaining_size ? remaining_size : pmm_entries[i].size;

		pmm_entries[i].size -= sub_size;
		if (pmm_entries[i].size == 0) {
			memmove(&pmm_entries[i], &pmm_entries[i + 1], (pmm_size - (i + 1)) * sizeof(struct mm_entry));
			pmm_size -= 1;
		} else {
			pmm_entries[i].addr += sub_size * 4096;
		}
		phys_pages_left -= sub_size;
		remaining_size -= sub_size;

		for (size_t i = 0; i < sub_size; i++) {
			size_t page_offset = size - remaining_size - sub_size + i;
			if (map_page((void *)((uintptr_t)virt_addr + page_offset * 4096), (void *)(block_addr + i * 4096), flags)) {
				return 1;
			}
		}
		if (remaining_size == 0) {
			break;
		}
	}
	if (remaining_size > 0) {
		return 1;
	}
	return 0;
}

static int pmm_free_unmap(void *virt_addr, size_t size) {
	size_t last_freed = PMM_MAX_SIZE;
	size_t added = pmm_size;
	for (size_t i = 0; i < size; i++) {
		uint64_t *phys_addr = get_phys_addr((uint8_t *)virt_addr + i * 4096);
		if (phys_addr == NULL) {
			return 1; // Page is not currently mapped
		}
		if (last_freed != PMM_MAX_SIZE && pmm_entries[last_freed].addr - 4096 == (uint64_t)phys_addr) {
			pmm_entries[last_freed].addr -= 4096;
			pmm_entries[last_freed].size++;
		} else if (last_freed != PMM_MAX_SIZE && pmm_entries[last_freed].addr + pmm_entries[last_freed].size * 4096 == (uint64_t)phys_addr) {
			pmm_entries[last_freed].size++;
		} else {
			size_t adjacent_ind = mark_adjacent(phys_addr);

			// Adjacent_ind is MAX_SIZE when it can't find anything
			if (adjacent_ind == PMM_MAX_SIZE) {
				if (pmm_size == PMM_MAX_SIZE) {
					return 1; // TODO: Find a workaround to make sure it never fails
				}
				pmm_entries[pmm_size].addr = (uint64_t)phys_addr;
				pmm_entries[pmm_size].size = 1;
				last_freed = pmm_size++;
			} else {
				last_freed = adjacent_ind;
			}
		}
		unmap_page((uint8_t *)virt_addr + i * 4096);
		phys_pages_left++;
	}
	for (size_t i = added; i < pmm_size; i++) {
		for (size_t j = 0; j < i; j++) {
			if (pmm_entries[i].addr == pmm_entries[j].addr + pmm_entries[j].size * 4096) {
				pmm_entries[j].size += pmm_entries[i].size;
				memmove(&pmm_entries[i], &pmm_entries[i + 1], (pmm_size - (i + 1)) * sizeof(struct mm_entry));
				i--;
				pmm_size--;
				break;
			}
			if (pmm_entries[i].addr + pmm_entries[i].size * 4096 == pmm_entries[j].addr) {
				pmm_entries[j].addr -= pmm_entries[i].size * 4096;
				pmm_entries[j].size += pmm_entries[i].size;
				memmove(&pmm_entries[i], &pmm_entries[i + 1], (pmm_size - (i + 1)) * sizeof(struct mm_entry));
				i--;
				pmm_size--;
				break;
			}
		}
	}
	shellSort(pmm_entries, pmm_size);
	return 0;
}

void *alloc_block(size_t size, uint16_t flags, bool is_kernel) {
	spinlock_lock(&vmm_lock);
	struct mm_entry *vmm_entries = (is_kernel ? vmm_kernel_entries : vmm_user_entries);
	size_t vmm_size = (is_kernel ? vmm_kernel_size : vmm_user_size);
	if (size == 0) {
		spinlock_unlock(&vmm_lock);
		return NULL;
	}
	void *ret_addr = NULL;
	for (int i = vmm_size - 1; i >= 0; i--) {
		if (vmm_entries[i].size >= size) {
			ret_addr = (void *)vmm_entries[i].addr;
			if (vmm_entries[i].size == size) {
				memmove(&vmm_entries[i], &vmm_entries[i + 1], (vmm_size - (i + 1)) * sizeof(struct mm_entry));
				if (is_kernel) {vmm_kernel_size--;} else {vmm_user_size--;}
			} else {
				vmm_entries[i].size -= size;
				vmm_entries[i].addr += size * 4096;
				while (i > 0 && vmm_entries[i].size > vmm_entries[i - 1].size) {
					struct mm_entry tmp = vmm_entries[i];
					vmm_entries[i] = vmm_entries[i-1];
					vmm_entries[i-1] = tmp;
				}
			}
			if (pmm_alloc_map(ret_addr, size, flags)) {
				spinlock_unlock(&vmm_lock);
				return NULL;
			}
			virt_pages_left -= size;
			spinlock_unlock(&vmm_lock);
			return ret_addr;
		}
	}
	spinlock_unlock(&vmm_lock);
	return NULL; // TODO: Find a way to defragment. (Maybe swap current processes to disk, kill, and restart them again)
}

int free_block(void *virt_addr, size_t size, bool is_kernel) {
	spinlock_lock(&vmm_lock);
	struct mm_entry *vmm_entries = (is_kernel ? vmm_kernel_entries : vmm_user_entries);
	size_t vmm_size = (is_kernel ? vmm_kernel_size : vmm_user_size);
	size_t result;
	if (size == 0 || __builtin_add_overflow((uintptr_t)virt_addr, size * 4096, &result) || ((uintptr_t)virt_addr & 0xFFF)) {
		spinlock_unlock(&vmm_lock);
		return 0;
	}
	
	for (size_t i = 0; i < vmm_size; i++) {
		if ((uintptr_t)virt_addr + size * 4096 == vmm_entries[i].addr) {
			vmm_entries[i].addr = (uintptr_t)virt_addr;
			vmm_entries[i].size += size;
			for (size_t j = 0; j < vmm_size; j++) {
				if (vmm_entries[j].addr + vmm_entries[j].size * 4096 == vmm_entries[i].addr) {
					vmm_entries[j].size += vmm_entries[i].size;
					memmove(&vmm_entries[i], &vmm_entries[i + 1], (vmm_size - (i + 1)) * sizeof(struct mm_entry));
					if (is_kernel) {vmm_kernel_size--;} else {vmm_user_size--;}
					if (j > i) {
						j--;
					}
					i = j;
					j = 0;
				}
			}
			while (i > 0 && vmm_entries[i].size > vmm_entries[i - 1].size) {
				struct mm_entry tmp = vmm_entries[i];
				vmm_entries[i] = vmm_entries[i-1];
				vmm_entries[i-1] = tmp;
				i--;
			}
			if (pmm_free_unmap(virt_addr, size)) {
				spinlock_unlock(&vmm_lock);
				return 1;
			}
			virt_pages_left += size;
			spinlock_unlock(&vmm_lock);
			return 0;
		}
		if ((uintptr_t)virt_addr == vmm_entries[i].addr + vmm_entries[i].size * 4096) {
			vmm_entries[i].size += size;
			for (size_t j = 0; j < vmm_size; j++) {
				if (vmm_entries[j].addr == vmm_entries[i].addr + vmm_entries[i].size * 4096) {
					vmm_entries[j].addr = vmm_entries[i].addr;
					vmm_entries[j].size += vmm_entries[i].size;
					memmove(&vmm_entries[i], &vmm_entries[i + 1], (vmm_size - (i + 1)) * sizeof(struct mm_entry));
					if (is_kernel) {vmm_kernel_size--;} else {vmm_user_size--;}
					i = j;
					j = 0;
				}
			}
			while (i > 0 && vmm_entries[i].size > vmm_entries[i - 1].size) {
				struct mm_entry tmp = vmm_entries[i];
				vmm_entries[i] = vmm_entries[i-1];
				vmm_entries[i-1] = tmp;
				i--;
			}
			if (pmm_free_unmap(virt_addr, size)) {
				spinlock_unlock(&vmm_lock);
				return 1;
			}
			virt_pages_left += size;
			spinlock_unlock(&vmm_lock);
			return 0;
		}
	}
	if (vmm_size == VMM_MAX_SIZE) {
		spinlock_unlock(&vmm_lock);
		return 1;
	}
	vmm_entries[vmm_size].addr = (uintptr_t)virt_addr;
	vmm_entries[vmm_size].size = size;
	size_t i = vmm_size;
	while (i > 0 && vmm_entries[i].size > vmm_entries[i - 1].size) {
		struct mm_entry tmp = vmm_entries[i];
		vmm_entries[i] = vmm_entries[i-1];
		vmm_entries[i-1] = tmp;
		i--;
	}
	if (is_kernel) {vmm_kernel_size++;} else {vmm_user_size++;}
	if (pmm_free_unmap(virt_addr, size)) {
		spinlock_unlock(&vmm_lock);
		return 1;
	}
	virt_pages_left += size;
	spinlock_unlock(&vmm_lock);
	return 0;
}

void print_pmm() {
	printf("PMM Entries:\n");
	for (size_t i = 0; i < pmm_size; i++) {
		printf("%u -> Base: %X | Size: %X\n", i, pmm_entries[i].addr, pmm_entries[i].size);
	}
	printf("Physical Pages Left: %X\n", phys_pages_left);
}

void print_vmm() {
	printf("VMM Kernel Entries:\n");
	for (size_t i = 0; i < vmm_kernel_size; i++) {
		printf("%u -> Base: %X | Size: %X\n", i, vmm_kernel_entries[i].addr, vmm_kernel_entries[i].size);
	}
	printf("VMM User Entries:\n");
	for (size_t i = 0; i < vmm_user_size; i++) {
		printf("%u -> Base: %X | Size: %X\n", i, vmm_user_entries[i].addr, vmm_user_entries[i].size);
	}
	printf("Virtual Pages Left: %X\n", virt_pages_left);
}

void mm_init(struct limine_memmap_response *mmap, struct limine_hhdm_response *hhdm, struct limine_executable_address_response *exec_address) {
	asm volatile ("cli");

	spinlock_init(&vmm_lock);

	uintptr_t text_start   = (uintptr_t)&__text_start;
    uintptr_t text_end     = (uintptr_t)&__text_end;
    uintptr_t rodata_start = (uintptr_t)&__rodata_start;
    uintptr_t rodata_end   = (uintptr_t)&__rodata_end;
    uintptr_t data_start   = (uintptr_t)&__data_start;
    uintptr_t data_end     = (uintptr_t)&__data_end;

	// Mark usable locations in the pmm
	hhdm_offset = hhdm->offset;
	for (size_t i = 0; i < mmap->entry_count; i++) {
		struct limine_memmap_entry *entry = mmap->entries[i];
		if (entry->type == LIMINE_MEMMAP_USABLE && entry->length != 0) {
			phys_pages_left += (entry->length) / 4096;
			pmm_entries[pmm_size].addr = entry->base;
			pmm_entries[pmm_size].size = (entry->length) / 4096;
			pmm_size += 1;
		}
	}
	// Order the entries from largest to smallest
	shellSort(pmm_entries, pmm_size);

	bool pat = false;

	uint32_t edx, unused;
	__cpuid(1, unused, unused, unused, edx);
	
	if ((edx & (1u << 16)) != 0) {
		pat = true;
		uint64_t pat = rdmsr(0x277);
		pat = (pat & ~(0xFFULL << 32)) | (0x01ULL << 32);
		wrmsr(0x277, pat);
	}

	// Map all physical ram
	for (size_t i = 0; i < mmap->entry_count; i++) {
		struct limine_memmap_entry *entry = mmap->entries[i];
		uint8_t write_combine = PTE_PAT(1) & (entry->type == LIMINE_MEMMAP_FRAMEBUFFER ? 0xFF : 0x00) & (pat ? 0xFF : 0x00);
		if (
			entry->type != LIMINE_MEMMAP_RESERVED && 
			entry->type != LIMINE_MEMMAP_BAD_MEMORY
		) {
			uint64_t base = entry->base;
			uint64_t end = base + entry->length;
			for (uint64_t phys_addr = base & ~0xFFFULL; phys_addr < end; phys_addr += 0x1000) {
				map_page((void *)(uintptr_t)(phys_addr + hhdm_offset), (void *)(uintptr_t)phys_addr, PTE_PRESENT(1) | PTE_RW(1) | PTE_US(0) | PTE_GLOBAL(1) | write_combine);
			}
		}
	}

	uintptr_t virt_base = (uintptr_t)(exec_address->virtual_base);
	uintptr_t phys_base = (uintptr_t)(exec_address->physical_base);

	// Map kernel segments
	for (uint64_t virt_addr = text_start & ~0xFFFULL; virt_addr < text_end; virt_addr += 0x1000) {
		map_page((void *)(uintptr_t)(virt_addr), (void *)(uintptr_t)((virt_addr - virt_base)) + phys_base, PTE_PRESENT(1) | PTE_US(0) | PTE_RW(0) | PTE_GLOBAL(1));
	}
	for (uint64_t virt_addr = data_start & ~0xFFFULL; virt_addr < data_end; virt_addr += 0x1000) {
		map_page((void *)(uintptr_t)(virt_addr), (void *)(uintptr_t)((virt_addr - virt_base)) + phys_base, PTE_PRESENT(1) | PTE_US(0) | PTE_RW(1) | PTE_GLOBAL(1));
	}
	for (uint64_t virt_addr = rodata_start & ~0xFFFULL; virt_addr < rodata_end; virt_addr += 0x1000) {
		map_page((void *)(uintptr_t)(virt_addr), (void *)(uintptr_t)((virt_addr - virt_base)) + phys_base, PTE_PRESENT(1) | PTE_US(0) | PTE_RW(0) | PTE_GLOBAL(1));
	}

	asm volatile ("wbinvd");

	// Enable Global Pages
	uint64_t cr4;
	asm volatile ("mov %%cr4, %0" : "=r"(cr4));
	cr4 |= (0x1 << 7);
	asm volatile ("mov %0, %%cr4" : : "r"(cr4) : "memory");

	// Load pml4 into cr3
	asm volatile ("mov %0, %%cr3" : : "r"(((uintptr_t)pml4 - virt_base) + phys_base) : "memory");

	// Mark Bootloader-Reclaimable memory as free
	for (size_t i = 0; i < mmap->entry_count; i++) {
		struct limine_memmap_entry *entry = mmap->entries[i];
		if (entry->type == LIMINE_MEMMAP_BOOTLOADER_RECLAIMABLE && entry->length != 0) {
			phys_pages_left += (entry->length) / 4096;
			pmm_entries[pmm_size].addr = entry->base;
			pmm_entries[pmm_size].size = (entry->length) / 4096;
			pmm_size += 1;
		}
	}
	shellSort(pmm_entries, pmm_size);

	vmm_user_entries[0].addr = 0x1000;
	virt_pages_left += vmm_user_entries[0].size = 0x7ffffffff;
	vmm_user_size = 1;

	struct limine_memmap_entry *last_entry = mmap->entries[mmap->entry_count - 1];
	uint64_t last_align = ((last_entry->base + last_entry->length + 4095) / 4096) * 4096;
	vmm_kernel_entries[0].addr = last_align + hhdm_offset;
	virt_pages_left += vmm_kernel_entries[0].size = (0xffffffff80000000 - last_align - hhdm_offset)/4096;

	vmm_kernel_entries[1].addr = data_end;
	virt_pages_left += vmm_kernel_entries[1].size = (0xffffffffffffffff - data_end + 1)/4096;
	
	vmm_kernel_size = 2;

	asm volatile ("sti");
}