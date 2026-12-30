#ifndef APIC_H
#define APIC_H 1

#include <stdint.h>
#include <acpi.h>
#include <memory.h>
#include <cpuid.h>
#include <stdio.h>

struct ioapic {
	uint64_t *addr;
	uint32_t gsi_base;
	uint32_t rde_num; // Number of Redirection Entries
};

#define PIC1		0x20		/* IO base address for master PIC */
#define PIC2		0xA0		/* IO base address for slave PIC */
#define PIC1_COMMAND	PIC1
#define PIC1_DATA	(PIC1+1)
#define PIC2_COMMAND	PIC2
#define PIC2_DATA	(PIC2+1)
#define PIC_EOI		0x20		/* End-of-interrupt command code */

#define ICW1_ICW4	0x01		/* Indicates that ICW4 will be present */
#define ICW1_SINGLE	0x02		/* Single (cascade) mode */
#define ICW1_INTERVAL4	0x04		/* Call address interval 4 (8) */
#define ICW1_LEVEL	0x08		/* Level triggered (edge) mode */
#define ICW1_INIT	0x10		/* Initialization - required! */

#define ICW4_8086	0x01		/* 8086/88 (MCS-80/85) mode */
#define ICW4_AUTO	0x02		/* Auto (normal) EOI */
#define ICW4_BUF_SLAVE	0x08		/* Buffered mode/slave */
#define ICW4_BUF_MASTER	0x0C		/* Buffered mode/master */
#define ICW4_SFNM	0x10		/* Special fully nested (not) */

#define CASCADE_IRQ 2

#define PIC_READ_IRR                0x0a    /* OCW3 irq ready next CMD read */
#define PIC_READ_ISR                0x0b    /* OCW3 irq service next CMD read */

#define PIT_CHANNEL_0 0x40
#define PIT_CHANNEL_1 0x41
#define PIT_CHANNEL_2 0x42
#define PIT_MODE_COMMAND 0x43

#define APIC_SPURIOUS 0xF0
#define MAX_IOAPICS 256

void apic_init(struct MADT *madt, uint64_t hhdm_offset);
void apic_eoi();
void apic_wrreg(uint32_t reg, uint32_t value);
uint32_t apic_rdreg(uint32_t reg);
void print_ioapic();

#endif