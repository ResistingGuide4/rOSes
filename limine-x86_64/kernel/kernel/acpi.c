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
    if (rsdp == NULL || sign == NULL)
        return NULL;

    struct SDT_Header *root;
    size_t entry_size;
    if (acpi_ext) {
        struct XSDP *extended = (struct XSDP *)rsdp;
        if (extended->XsdtAddress == 0 || extended->XsdtAddress > UINTPTR_MAX - hhdm_offset) {
            return NULL;
		}
        root = (struct SDT_Header *)(uintptr_t)(extended->XsdtAddress + hhdm_offset);
        entry_size = sizeof(uint64_t);
        if (strncmp(root->Signature, "XSDT", 4) != 0) {
            return NULL;
		}
    } else {
        if (rsdp->RsdtAddress == 0 || rsdp->RsdtAddress > UINTPTR_MAX - hhdm_offset) {
            return NULL;
		}
        root = (struct SDT_Header *)(uintptr_t)(rsdp->RsdtAddress + hhdm_offset);
        entry_size = sizeof(uint32_t);
        if (strncmp(root->Signature, "RSDT", 4) != 0) {
            return NULL;
		}
    }

    if (root->Length < sizeof(*root) || (root->Length - sizeof(*root)) % entry_size != 0 || !do_checksum(root)) {
        return NULL;
	}

    size_t entries = (root->Length - sizeof(*root)) / entry_size;
    for (size_t i = 0; i < entries; i++) {
        uint64_t address;
        if (acpi_ext) {
            address = ((struct XSDT *)root)->entries[i];
		} else {
            address = ((struct RSDT *)root)->entries[i];
		}
        if (address == 0 || address > UINTPTR_MAX - hhdm_offset) {
            continue;
		}

        struct SDT_Header *h = (struct SDT_Header *)(uintptr_t)(address + hhdm_offset);
        if (h->Length < sizeof(*h) || !do_checksum(h)) {
            continue;
		}
        if (!strncmp(h->Signature, sign, 4)) {
            return h;
		}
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