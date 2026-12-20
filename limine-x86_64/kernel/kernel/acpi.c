#include <acpi.h>

bool acpi_ext = false;

struct RSDP *rsdp;
static size_t hhdm_offset;

bool do_checksum(struct SDT_Header *tableHeader)
{
    unsigned char sum = 0;

    for (size_t i = 0; i < tableHeader->Length; i++)
    {
        sum += ((char *) tableHeader)[i];
    }

    return sum == 0;
}

// sign is the Signature that the table has
void *find_sdt(char *sign) {
	struct RSDT *rsdt = ((struct RSDT *) ((uint64_t)rsdp->RsdtAddress + hhdm_offset));
    struct XSDT *xsdt;
	if (acpi_ext) {
		xsdt = (struct XSDT *) ((uint64_t)((struct XSDP *)rsdp)->XsdtAddress + hhdm_offset);
	}

    int entries = (rsdt->header.Length - sizeof(rsdt->header)) / (acpi_ext ? 8 : 4);

    for (int i = 0; i < entries; i++)
    {
        struct SDT_Header *h;
		if (acpi_ext) {
			h = (struct SDT_Header *) (xsdt->entries[i] + hhdm_offset);
		} else {
			h = (struct SDT_Header *) (rsdt->entries[i] + hhdm_offset);
		}
        if (!strncmp(h->Signature, sign, 4))
            return (void *) h;
    }

    // No FACP found
    return NULL;
}

void acpi_init(struct RSDP *rsdp_p, size_t hhdm_offset_p) {
	rsdp = rsdp_p;
	hhdm_offset = hhdm_offset_p;
	if (rsdp->Revision >= 2) {
		acpi_ext = true;
	}
}