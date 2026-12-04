#ifndef MEMORY_H
#define MEMORY_H 1

#include <limine.h>
#include <stddef.h>

void mm_init(struct limine_memmap_response *mmap, struct limine_hhdm_response *hhdm, struct limine_executable_address_response *exec_address);

void print_pmm();

#endif