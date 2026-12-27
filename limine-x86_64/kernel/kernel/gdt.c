#include <gdt.h>

#include <string.h>

#define GDT_MAX_DESCRIPTORS 6

extern void reloadSegments(void);
extern uintptr_t kernel_stack_top;

tss_t tss_1;

gdt_entry_t gdt[GDT_MAX_DESCRIPTORS];

void create_gdt_entry(uint16_t index, uint32_t base, uint32_t limit, uint16_t flags) {
    if (limit > 0xFFFFF) {
        return;
    }
    gdt_entry_t *ret_entry = &gdt[index];

    ret_entry->limit_low = limit & 0xFFFF;
    ret_entry->base_low = base & 0xFFFF;
    ret_entry->base_mid = (base >> 0x10) & 0xFF;
    ret_entry->access = flags & 0xFF;
    ret_entry->limit_high = (limit >> 0x10) & 0xF;
    ret_entry->flags = (flags >> 0xC) & 0xF;
    ret_entry->base_high = (base >> 0x18) & 0xFF;
}


void extend_gdt_entry(uint16_t index, uint32_t base_high) {
    gdt_entry_t *ret_entry = &gdt[index];

    memcpy(ret_entry, &base_high, 43);
}

uintptr_t get_tss() {
	return (uintptr_t)&tss_1;
}

void gdt_init(void) {
	asm volatile ("cli");
    gdtr_t gdtr;
    // Initialize the GDT
    create_gdt_entry(0, 0, 0, 0);
    create_gdt_entry(1, 0, 0xFFFFF, (GDT_CODE_PL0));
    create_gdt_entry(2, 0, 0xFFFFF, (GDT_DATA_PL0));
    create_gdt_entry(3, 0, 0xFFFFF, (GDT_DATA_PL3));
    create_gdt_entry(4, 0, 0xFFFFF, (GDT_CODE_PL3));
    create_gdt_entry(5, (uint32_t)((uintptr_t)(&tss_1) & 0xFFFFFFFF), sizeof(tss_t) - 1, SEG_CODE_EXA | SEG_PRES(1));
  	extend_gdt_entry(6, (uint32_t)((uintptr_t)(&tss_1) >> 32));

    tss_1.rsp0 = kernel_stack_top;
    tss_1.iopb = sizeof(tss_t);

    gdtr.limit = (sizeof gdt) - 1;
    gdtr.base = (uint64_t)&gdt[0];

    asm volatile ("lgdt %0" : : "m"(gdtr) : "memory");
    reloadSegments();

/*
    asm volatile (
        "movw $0x28, %%ax\n\t\
        ltr %%ax" : : : "eax"
    );
*/
	asm volatile ("sti");
}