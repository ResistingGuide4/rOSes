#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <memory.h>

struct pmm_entry {
	uint64_t addr;
	uint64_t size; // In pages
};

#define PMM_MAX_SIZE 1024

struct pmm_entry pmm_entries[PMM_MAX_SIZE];
size_t pmm_size = 0;
size_t phys_pages_left = 0;

size_t hhdm_offset;

extern char __text_start[];
extern char __text_end[];
extern char __rodata_start[];
extern char __rodata_end[];
extern char __data_start[];
extern char __data_end[];

__attribute__((aligned(4096)))
uint64_t pml4[512];

// Sort the selected entry list by Descending Size
static void shellSort(struct pmm_entry *arr, size_t size) {
    int n = size;

    // Start with a large gap, then reduce it step by step
    for (int gap = n / 2; gap > 0; gap /= 2) {

        // Perform a "gapped" insertion sort for this gap size
        for (int i = gap; i < n; i++) {
            
            // Current element to be placed correctly
        	struct pmm_entry temp = arr[i];  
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

// Allocate a Single Page
static void *alloc_page() {
	if (phys_pages_left == 0) {
		// TODO: Swap out to Disk
		return NULL;
	}

	uint8_t *return_addr = (uint8_t *)pmm_entries[pmm_size - 1].addr;
	pmm_entries[pmm_size - 1].size -= 1;
	if (pmm_entries[pmm_size - 1].size == 0) {
		memmove(pmm_entries + pmm_size - 1, pmm_entries + pmm_size, (PMM_MAX_SIZE - (pmm_size)) * sizeof(struct pmm_entry));
		pmm_size -= 1;
	} else {
		pmm_entries[pmm_size - 1].addr += 4096;
	}
	phys_pages_left--;
	memset(return_addr + hhdm_offset, '\0', 4096);

	return return_addr;
}

// Map the virtual address using the structure stored in pml4
static int map_page(void *virt_addr, void *phys_addr) {
    phys_addr = (void *)((uintptr_t)phys_addr & ~0xFFF);
    virt_addr = (void *)((uintptr_t)virt_addr & ~0xFFF);

	unsigned long pml4_index = (uint64_t)virt_addr >> 39 & 0x1FF;
	unsigned long pdpt_index = (uint64_t)virt_addr >> 30 & 0x1FF;
	unsigned long pd_index = (uint64_t)virt_addr >> 21 & 0x1FF;
	unsigned long pt_index = (uint64_t)virt_addr >> 12 & 0x1FF;

	if ((pml4[pml4_index] & 0x1) == 0) {
		pml4[pml4_index] = (uint64_t)alloc_page()| 0x7;
	}
	uint64_t *pdpt = (uint64_t *)((pml4[pml4_index] & ~0xFFFULL) + hhdm_offset);

	if ((pdpt[pdpt_index] & 0x1) == 0) {
		pdpt[pdpt_index] = (uint64_t)alloc_page()| 0x7;
	}
	uint64_t *pd = (uint64_t *)((pdpt[pdpt_index] & ~0xFFFULL) + hhdm_offset);

	if ((pd[pd_index] & 0x1) == 0) {
		pd[pd_index] = (uint64_t)alloc_page()| 0x7;
	}

	uint64_t *pt = (uint64_t *)((pd[pd_index] & ~0xFFFULL) + hhdm_offset);

	if ((pt[pt_index] & 0x1) == 0x1) {
		pt[pt_index] &= ~0x1;
		asm volatile ("invlpg %0" : : "m"(phys_addr) : "memory");
		// TODO: Invalidate for other cores
	}

	pt[pt_index] = (uint64_t)phys_addr | 0x7;

	return 0;
}

// 0 - Success | >0 - Failure
// Size is in pages
static int pmm_alloc_assign(void *virt_addr, size_t size) {
	if (size > phys_pages_left) {
		// TODO: Swap out to Disk
		return 1;
	}

	for (int i = pmm_size - 1; i <= 0; i--) {
		if (pmm_entries[i].size >= size) {
			// Found the best fit entry
			pmm_entries[i].size -= size;
			if (pmm_entries[i].size == 0) {
				memmove(pmm_entries + i, pmm_entries + i + 1, (PMM_MAX_SIZE - (i + 1)) * sizeof(struct pmm_entry));
				pmm_size -= 1;
			} else {
				pmm_entries[i].addr += size * 4096;
			}
			phys_pages_left -= size;

			// TODO: Assign pages to specified virtual block
			return 0;
		}
	}
	// Didn't find proper entry, so use a comination of the last ones

}

void print_pmm() {
	printf("PMM Entries:\n");
	for (size_t i = 0; i < pmm_size; i++) {
		printf("%u -> Base: %X | Size: %X\n", i, pmm_entries[i].addr, pmm_entries[i].size);
	}
}

void mm_init(struct limine_memmap_response *mmap, struct limine_hhdm_response *hhdm, struct limine_executable_address_response *exec_address) {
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
			phys_pages_left += (entry->length - 1) / 4096;
			pmm_entries[pmm_size].addr = entry->base;
			pmm_entries[pmm_size].size = (entry->length - 1) / 4096;
			pmm_size += 1;
		}
	}
	// Order the entries from largest to smallest
	shellSort(pmm_entries, pmm_size);

	// Map all physical ram
	for (size_t i = 0; i < mmap->entry_count; i++) {
		struct limine_memmap_entry *entry = mmap->entries[i];
		if (
			entry->type != LIMINE_MEMMAP_RESERVED && 
			entry->type != LIMINE_MEMMAP_RESERVED_MAPPED && 
			entry->type != LIMINE_MEMMAP_BAD_MEMORY
		) {
			uint64_t base = entry->base;
			uint64_t end = base + entry->length;
			for (uint64_t phys_addr = base & ~0xFFFULL; phys_addr < end; phys_addr += 0x1000) {
				map_page((void *)(uintptr_t)(phys_addr + hhdm_offset), (void *)(uintptr_t)phys_addr);
			}
		}
	}

	uintptr_t virt_base = (uintptr_t)(exec_address->virtual_base);
	uintptr_t phys_base = (uintptr_t)(exec_address->physical_base);

	// Map kernel segments
	for (uint64_t virt_addr = text_start & ~0xFFFULL; virt_addr < text_end; virt_addr += 0x1000) {
		map_page((void *)(uintptr_t)(virt_addr), (void *)(uintptr_t)((virt_addr - virt_base)) + phys_base);
	}
	for (uint64_t virt_addr = data_start & ~0xFFFULL; virt_addr < data_end; virt_addr += 0x1000) {
		map_page((void *)(uintptr_t)(virt_addr), (void *)(uintptr_t)((virt_addr - virt_base)) + phys_base);
	}
	for (uint64_t virt_addr = rodata_start & ~0xFFFULL; virt_addr < rodata_end; virt_addr += 0x1000) {
		map_page((void *)(uintptr_t)(virt_addr), (void *)(uintptr_t)((virt_addr - virt_base)) + phys_base);
	}

	// Load pml4 into cr3
	asm volatile ("mov %0, %%cr3" : : "r"(((uintptr_t)pml4 - virt_base) + phys_base) : "memory");

	// Mark Bootloader-Reclaimable memory as free
	for (size_t i = 0; i < mmap->entry_count; i++) {
		struct limine_memmap_entry *entry = mmap->entries[i];
		if (entry->type == LIMINE_MEMMAP_BOOTLOADER_RECLAIMABLE && entry->length != 0) {
			phys_pages_left += (entry->length - 1) / 4096;
			pmm_entries[pmm_size].addr = entry->base;
			pmm_entries[pmm_size].size = (entry->length - 1) / 4096;
			pmm_size += 1;
		}
	}
	shellSort(pmm_entries, pmm_size);
}