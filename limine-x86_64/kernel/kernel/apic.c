#include <apic.h>

uint32_t *lapic;
static bool x2;

struct ioapic ioapics[MAX_IOAPICS];
size_t ioapics_size = 0;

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

static inline void outb(uint16_t port, uint8_t val) {
    __asm__ volatile ( "outb %b0, %w1" : : "a"(val), "Nd"(port) : "memory");
}

static inline uint8_t inb(uint16_t port) {
    uint8_t ret;
    __asm__ volatile ( "inb %w1, %b0"
                   : "=a"(ret)
                   : "Nd"(port)
                   : "memory");
    return ret;
}

static inline void io_wait(void) {
    outb(0x80, 0);
}

void PIC_set_mask(uint8_t IRQline) {
    uint16_t port;
    uint8_t value;

    if(IRQline < 8) {
        port = PIC1_DATA;
    } else {
        port = PIC2_DATA;
        IRQline -= 8;
    }
    value = inb(port) | (1 << IRQline);
    outb(port, value);
}

void PIC_clear_mask(uint8_t IRQline) {
    uint16_t port;
    uint8_t value;

    if(IRQline < 8) {
        port = PIC1_DATA;
    } else {
        port = PIC2_DATA;
        IRQline -= 8;
    }
    value = inb(port) & ~(1 << IRQline);
    outb(port, value);        
}

//Offset 1 (IRQ 0-7) Master
//Offset 2 (IRQ 8-15) Slave
void PIC_remap(int offset1, int offset2)
{
	outb(PIC1_COMMAND, ICW1_INIT | ICW1_ICW4);  // starts the initialization sequence (in cascade mode)
	io_wait();
	outb(PIC2_COMMAND, ICW1_INIT | ICW1_ICW4);
	io_wait();
	outb(PIC1_DATA, offset1);                 // ICW2: Master PIC vector offset
	io_wait();
	outb(PIC2_DATA, offset2);                 // ICW2: Slave PIC vector offset
	io_wait();
	outb(PIC1_DATA, 1 << CASCADE_IRQ);        // ICW3: tell Master PIC that there is a slave PIC at IRQ2
	io_wait();
	outb(PIC2_DATA, CASCADE_IRQ);             // ICW3: tell Slave PIC its cascade identity
	io_wait();
	
	outb(PIC1_DATA, ICW4_8086);               // ICW4: have the PICs use 8086 mode (and not 8080 mode)
	io_wait();
	outb(PIC2_DATA, ICW4_8086);
	io_wait();

	// Unmask both PICs.
	outb(PIC1_DATA, 0);
	outb(PIC2_DATA, 0);
}

uint32_t ioapic_rdreg(void *ioapicaddr, uint32_t reg)
{
   uint32_t volatile *ioapic = (uint32_t volatile *)ioapicaddr;
   ioapic[0] = (reg & 0xff);
   return ioapic[4];
}

void ioapic_wrreg(void *ioapicaddr, uint32_t reg, uint32_t value)
{
   uint32_t volatile *ioapic = (uint32_t volatile *)ioapicaddr;
   ioapic[0] = (reg & 0xff);
   ioapic[4] = value;
}

void ioapic_enable_irq(uint8_t vector, uint8_t gsi, bool low, bool level, uint32_t apic_id) {
	for (size_t i = 0; i < ioapics_size; i++) {
		if (gsi < ioapics[i].gsi_base + ioapics[i].rde_num - gsi && gsi >= ioapics[i].gsi_base) {
			ioapic_wrreg(ioapics[i].addr, 0x10 + (gsi - ioapics[i].gsi_base)*2, vector | low << 13 | level << 15);
			ioapic_wrreg(ioapics[i].addr, 0x11 + (gsi - ioapics[i].gsi_base)*2, apic_id << 24);
		}
	}
}

void apic_wrreg(uint32_t reg, uint32_t value) {
	if (reg > 0x3f0) {
		return;
	}
	if (x2) {
		wrmsr((reg >> 4) + 0x800, value);
	} else {
		*(lapic + reg/4) = value;
	}
}

uint32_t apic_rdreg(uint32_t reg) {
	if (reg > 0x3f0) {
		return 0x00000000;
	}
	if (x2) {
		return rdmsr((reg >> 4) + 0x800);
	} else {
		return *(lapic + reg/4);
	}
}

void apic_eoi() {
	apic_wrreg(0xb0, 0);
}

void print_ioapic() {
	printf("IOAPICS:\n");
	for (size_t i = 0; i < ioapics_size; i++) {
		printf("%u -> Addr: %X | GSI Base: %u | GSI's Covering: %u\n", i, (uintptr_t)ioapics[i].addr, ioapics[i].gsi_base, ioapics[i].rde_num);
	}
}

void apic_init(struct MADT *madt, uint64_t hhdm_offset) {
	if (madt == NULL) {
		return;
	}

	// Check for x2APIC Compatibility
	uint32_t ebx, ecx, edx, unused;
	__cpuid(1, unused, ebx, ecx, edx);

	wrmsr(0x1B, rdmsr(0x1B) | 0x800);
	
	if ((ecx & (0x1 << 21)) == 0) {
		x2 = false;
		
		lapic = (uint32_t *)(madt->LAPICAddress + hhdm_offset);
		map_page(lapic, (void *)(uint64_t)(madt->LAPICAddress), PTE_PRESENT(1) | PTE_RW(1) | PTE_PCD(1) | PTE_GLOBAL(1));
	} else {
		x2 = true;

		wrmsr(0x1B, rdmsr(0x1B) | (0x3 << 10));
	}

	uint32_t current_apic = (ebx >> 24) & 0xFF;

	if (x2) {
		__cpuid(0x0B, unused, ebx, ecx, edx);
		current_apic = edx;
	}

	struct MADT_Entry *ptr = madt->entries;
	while ((uint8_t *)ptr < (uint8_t *)madt + madt->header.Length) {
		if (ptr->EntryType == 1) {
			if (ioapics_size == MAX_IOAPICS) {
				break;
			}
			struct MADT_Entry_1 *data = (struct MADT_Entry_1 *)ptr->data;
			ioapics[ioapics_size].addr = (uint64_t *)(data->IOAPIC_Addr + hhdm_offset);
			ioapics[ioapics_size].gsi_base = data->GSI_Base;
			map_page(ioapics[ioapics_size].addr, (uint8_t *)(ioapics[ioapics_size].addr) - hhdm_offset, PTE_PRESENT(1) | PTE_RW(1) | PTE_GLOBAL(1) | PTE_PCD(1));
			ioapics[ioapics_size].rde_num = ((ioapic_rdreg(ioapics[ioapics_size].addr, 0x1) >> 16) & 0xFF) + 1;
			ioapics_size++;
		}
		ptr = (struct MADT_Entry *)((uint8_t *)ptr + ptr->EntrySize);
	}

	#define TARGET_IRQ 1
	bool irq1_found = false;
	ptr = madt->entries;
	while ((uint8_t *)ptr < (uint8_t *)madt + madt->header.Length) {
		struct MADT_Entry_2 *rde = (struct MADT_Entry_2 *)(ptr->data);
		if (ptr->EntryType == 2 && rde->IRQ_Source == TARGET_IRQ) {
			ioapic_enable_irq(0x21, rde->GSI, (rde->flags & 0x3) == 3, ((rde->flags >> 2) & 0x3) == 3, (uint8_t)current_apic);
			irq1_found = true;
		}
		ptr = (struct MADT_Entry *)((uint8_t *)ptr + ptr->EntrySize);
	}

	if (irq1_found == false) {
		ioapic_enable_irq(0x21, 0x1, false, false, (uint32_t)current_apic);
	}

	apic_wrreg(APIC_SPURIOUS, apic_rdreg(APIC_SPURIOUS) | 0x125);

	// Mask the LVT Interrupts for now
	for (size_t i = 0x320; i < 0x380; i += 0x10) {
		apic_wrreg(i, 0x1 << 16);
	}

	PIC_remap(0x20, 0x28);
    
    for (int i = 0; i < 16; i++) {
        PIC_set_mask(i);
    }

	apic_wrreg(0x3E0, 0x3); // Use LVT Timer divisor 16
	apic_wrreg(0x380, 0xFFFFFFFF); // Initialize the LVT Timer to -1

	outb(PIT_MODE_COMMAND, 0x30); // Initialize PIT to One-shot, Low-High Mode
	outb(0x40,(3579545/300)&0xFF);		// Low byte
	outb(0x40,((3579545/300)&0xFF00)>>8);	// High byte

	// Wait until the PIT elapses
	while (1) {
		outb(0x43, 0xE2);
		uint8_t status = inb(0x40);

		if (status & 0x80) {
			break;
		}

		asm volatile ("pause");
	}

	apic_wrreg(0x320, 0x1 << 16); // Mask the LVT Timer
	uint32_t apic_10ms = 0xFFFFFFFF - apic_rdreg(0x390);

	apic_wrreg(0x320, 32 | (1 << 17));
	apic_wrreg(0x3E0, 0x3); // Use LVT Timer divisor 16
	apic_wrreg(0x380, apic_10ms); // Initialize the LVT Timer to -1
}