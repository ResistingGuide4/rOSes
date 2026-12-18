#ifndef ACPI_H
#define ACPI_H 1

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

struct SDT_Header {
	char Signature[4];
	uint32_t Length;
	uint8_t Revision;
	uint8_t Checksum;
	char OEMID[6];
	char OEMTableID[8];
	uint32_t OEMRevision;
	uint32_t CreatorID;
	uint32_t CreatorRevision;
} __attribute__((packed));

struct MADT_Entry {
	uint8_t EntryType;
	uint8_t EntrySize;
	uint8_t data[];
} __attribute__((packed));

// structure for revision 0 (version 1.0)
struct RSDP {
	char Signature[8];
	uint8_t Checksum;
	char OEMID[6];
	uint8_t Revision;
	uint32_t RsdtAddress;
} __attribute__((packed));

// structure for revision 2 (version 2.0+)
struct XSDP {
	char Signature[8];
	uint8_t Checksum;
	char OEMID[6];
	uint8_t Revision;
	uint32_t RsdtAddress; // deprecated since version 2.0

	uint32_t Length;
	uint64_t XsdtAddress;
	uint8_t ExtendedChecksum;
	uint8_t reserved[3];
} __attribute__((packed));

struct XSDT {
	struct SDT_Header header;
	uint64_t entries[];
};

struct RSDT {
	struct SDT_Header header;
	uint32_t entries[];
};

struct MADT {
	struct SDT_Header header;
	uint32_t LAPICAddress;
	uint32_t Flags;
	struct MADT_Entry entries[];
};

void *find_sdt(char *sign);
void acpi_init(struct RSDP *rsdp_p, size_t hhdm_offset_p);

#endif