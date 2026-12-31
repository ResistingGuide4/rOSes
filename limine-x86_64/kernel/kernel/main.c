#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>

#include <limine.h>

#include <tty.h>
#include <gdt.h>
#include <memory.h>
#include <interrupt.h>
#include <acpi.h>
#include <apic.h>
#include <heap.h>
#include <threads.h>
#include <keyboard.h>

// Set the base revision to 6, this is recommended as this is the latest
// base revision described by the Limine boot protocol specification.
// See specification for further info.

__attribute__((used, section(".limine_requests")))
static volatile uint64_t limine_base_revision[] = LIMINE_BASE_REVISION(6);

// The Limine requests can be placed anywhere, but it is important that
// the compiler does not optimise them away, so, usually, they should
// be made volatile or equivalent, _and_ they should be accessed at least
// once or marked as used with the "used" attribute as done here.

__attribute__((used, section(".limine_requests")))
static volatile struct limine_framebuffer_request framebuffer_reclaim = {
    .id = LIMINE_FRAMEBUFFER_REQUEST_ID,
    .revision = 0
};
struct limine_framebuffer_response framebuffer_response;

__attribute__((used, section(".limine_requests")))
static volatile struct limine_memmap_request memmap_reclaim = {
    .id = LIMINE_MEMMAP_REQUEST_ID,
    .revision = 0
};
struct limine_memmap_response memmap_response;

__attribute__((used, section(".limine_requests")))
static volatile struct limine_hhdm_request hhdm_reclaim = {
    .id = LIMINE_HHDM_REQUEST_ID,
    .revision = 0
};
struct limine_hhdm_response hhdm_response;


__attribute__((used, section(".limine_requests")))
static volatile struct limine_executable_address_request executable_address_reclaim = {
    .id = LIMINE_EXECUTABLE_ADDRESS_REQUEST_ID,
    .revision = 0
};
struct limine_executable_address_response executable_address_response;

__attribute__((used, section(".limine_requests")))
static volatile struct limine_rsdp_request rsdp_reclaim = {
    .id = LIMINE_RSDP_REQUEST_ID,
    .revision = 0
};
struct limine_rsdp_response rsdp_response;

struct limine_executable_address_response executable_address_response;

// Finally, define the start and end markers for the Limine requests.
// These can also be moved anywhere, to any .c file, as seen fit.

__attribute__((used, section(".limine_requests_start")))
static volatile uint64_t limine_requests_start_marker[] = LIMINE_REQUESTS_START_MARKER;

__attribute__((used, section(".limine_requests_end")))
static volatile uint64_t limine_requests_end_marker[] = LIMINE_REQUESTS_END_MARKER;

__attribute__((aligned(16)))
static uint8_t kernel_stack[16384];
uintptr_t kernel_stack_top = (uintptr_t)kernel_stack + sizeof(kernel_stack);

// Halt and catch fire function.
static void hcf(void) {
    for (;;) {
        asm ("hlt");
    }
}

// Scale an 8-bit colour channel value to the size the framebuffer gives the
// channel and move it into place within a pixel.
static uint32_t fb_channel(uint8_t value, uint8_t mask_size, uint8_t mask_shift) {
    uint64_t max = ((uint64_t)1 << mask_size) - 1;
    return (uint32_t)((value * max / 255) << mask_shift);
}

// Build a pixel from 8-bit red, green and blue values following the channel
// layout of the framebuffer.
static uint32_t fb_pixel(struct limine_framebuffer *fb, uint8_t red, uint8_t green, uint8_t blue) {
    return fb_channel(red, fb->red_mask_size, fb->red_mask_shift)
         | fb_channel(green, fb->green_mask_size, fb->green_mask_shift)
         | fb_channel(blue, fb->blue_mask_size, fb->blue_mask_shift);
}

// Print a nice pattern to a framebuffer as an example.
static void fb_pattern(struct limine_framebuffer *fb) {
    volatile uint32_t *fb_ptr = fb->address;
    for (size_t y = 0; y < fb->height; y++) {
        for (size_t x = 0; x < fb->width; x++) {
            uint8_t nX = x * 255 / fb->width;
            uint8_t nY = y * 255 / fb->height;
            fb_ptr[y * (fb->pitch / 4) + x] = fb_pixel(fb, 255, nX, nY);
        }
    }
}

typedef void (*init_fn_t)(void);

extern init_fn_t __init_array_start[];
extern init_fn_t __init_array_end[];

static void run_global_cstrs(void) {
    for (init_fn_t *fn = __init_array_start; fn < __init_array_end; ++fn) {
        (*fn)();
    }
}

volatile size_t counter1 = 0;

volatile size_t counter2 = 0;

void thread2(){
	while (1) {
		if (counter2 > 100000) {
			kill_thread(57);
			kill_thread(1);
			asm volatile ("hlt");
		}
		counter2++;
	}
}

extern void init_ssp(void);

// The following will be our kernel's entry point.
// If renaming kmain() to something else, make sure to change the
// linker script accordingly.
void kmain(void) {
    init_ssp();

	// Get data from requests so memory can be reclaimed
	memcpy(&framebuffer_response, framebuffer_reclaim.response, sizeof(struct limine_framebuffer_response));
	memcpy(&memmap_response, memmap_reclaim.response, sizeof(struct limine_memmap_response));
	memcpy(&hhdm_response, hhdm_reclaim.response, sizeof(struct limine_hhdm_response));
	memcpy(&executable_address_response, executable_address_reclaim.response, sizeof(struct limine_executable_address_response));
	memcpy(&rsdp_response, rsdp_reclaim.response, sizeof(struct limine_executable_address_response));

	gdt_init();
	idt_init();
	acpi_init(rsdp_response.address, hhdm_response.offset);
    run_global_cstrs();

    // Ensure the bootloader actually understands our base revision (see spec).
    if (LIMINE_BASE_REVISION_SUPPORTED(limine_base_revision) == false) {
        hcf();
    }

    // Ensure we got a framebuffer.
    if (framebuffer_reclaim.response == NULL
     || framebuffer_reclaim.response->framebuffer_count < 1) {
        hcf();
    }

	mm_init(&memmap_response, &hhdm_response, &executable_address_response);
	heap_init();
	struct MADT *madt = (struct MADT *)find_sdt("APIC");
	apic_init(madt, hhdm_response.offset);

	thread_init(kernel_stack_top);
	new_thread((uintptr_t)thread2, NULL, true, 1);

	new_thread((uintptr_t)keycode_handler, NULL, true, 2);

    // Print the pattern to every framebuffer.
    for (uint64_t i = 0; i < framebuffer_response.framebuffer_count; i++) {
        struct limine_framebuffer *framebuffer = framebuffer_response.framebuffers[i];

        // Ensure the framebuffer has 32-bit RGB pixels, the only kind we handle.
        if (framebuffer->memory_model != LIMINE_FRAMEBUFFER_RGB || framebuffer->bpp != 32) {
            hcf();
        }

        fb_pattern(framebuffer);
        terminal_initialize(framebuffer->width/2 - 130, framebuffer->height/2 - 144, framebuffer);
		terminal_setcolor(0x44, 0xb3, 0xFF, 0, 0, 0);
		//printf(" EqqGbEDBB@@@@@@@@@BDEEbQggK \nS@@S|rEEI22222GI222rrEt||Q@5E\n{EE||||||||||||||||||||||eEE|\n{sZQQgZgga||||||||[ggpQg@}|Zs\ns}|eEBBg@Qa|qqga|2@EQ@DEI||a2\n55||Z@@BgQ5[@@@@aQ&Qg@@}|||5B\n52||||ZBDZ5c@@@@IQDZBy||||{2@\nQ{a|||||Z2K|eEES|EZr||||||oQ@\n@5i||||||||||||||||||||||[i@@\n@Qea||||||s|||||||s||||||yQ@ \n @5I|||||2Qa|||||Qg|||||dQ@  \n  @ai||||EED||||ZEEr|||2Q@   \n   @ai|||||||qqa||||||2Q@    \n    @gIs|||||Q@S|||||3Q@     \n     @gXa||||sS||||[yQ@      \n      @Qa2a|||||||3[g@       \n        @gm2gqqq3Eq@         \n          @gmPDEqg@          \n");
		printf("Hello World from rOSes!\n");
    }
	/*for (volatile size_t i = 0; i < 0x18000; i++) {
		*(uint8_t *)(block + i) = (i + 26)%256;
		if (*(uint8_t *)(block + i) != (i + 26)%256) {
			asm volatile ("cli\n\thlt");
		}
	}*/

	while (1) {
		counter1++;
	}

    // We're done, just hang...
    hcf();
}