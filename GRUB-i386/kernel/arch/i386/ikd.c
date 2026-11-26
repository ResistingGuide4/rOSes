#include <kernel/ikd.h>
#include <kernel/keyboard.h>
#include <kernel/pmm.h>
#include <kernel/vmm.h>
#include <kernel/heap.h>
#include <kernel/thread.h>

#include <stdio.h>
#include <string.h>

static inline uint8_t inb(uint16_t port) {
    uint8_t ret;
    __asm__ volatile ( "inb %w1, %b0"
                   : "=a"(ret)
                   : "Nd"(port)
                   : "memory");
    return ret;
}
static inline void outb(uint16_t port, uint8_t val) {
    __asm__ volatile ( "outb %b0, %w1" : : "a"(val), "Nd"(port) : "memory");
}

static char *interrupt_names[] = {
    "Divide Error", "Debug Exception", "NMI Interrupt", "Breakpoint", "Overflow", "BOUND Range Exceeded", "Invalid Opcode", "Device Not Available",
    "Double Fault", "Coprocessor Segment Overrun", "Invalid TSS", "Segment Not Present", "Stack-Segment Fault", "General Protection", "Page Fault", "N/A", 
    "Math Fault", "Alignment Check", "Machine Check", "SIMD Floating-Point Exception", "Virtualization Exception", "Control Protection Exception"
};

// Each index corresponds to a value in the command_t enum
static char *help_descriptions[] = {
    "Command: help <command>\n"
    "Displays information about possible commands\n"
    "Possible Commands: dump, test, info, kill, exit\n",

    "Command: dump <reg, pmm, vmm, heap, mmap, threads>\n"
    "'Dumps' necessary information about the specified component\n"
    "Note: reg means registers and mmap is the Memory Map from GRUB\n",

    "Command: test <pmm, vmm, heap>\n"
    "Runs unit tests on specified components\n",

    "Command: info\n"
    "Displays info about the interrupt that triggered the IKD\n",

    "Command: exit\n"
    "Exits the IKD back into normal execution\n"
    "Note: Do not run this command unless the interrupt was not an error or the issue has been fixed\n",

    "Command: kill <thread index>\n"
    "Kills the specified kernel thread\n"
    "Note: Killing the current thread will exit the IKD\n"
};

uint8_t extended = 0;
bool exit = false;

uint8_t unicode_stack[40];
uint8_t *unicode_stack_top = unicode_stack - 1;

terminal_t ikd_terminal;

static void selector_err(uint32_t err_code) {
    printf("Originated %s\n", (err_code & 0x1 ? "Externally" : "Internally"));
    if (err_code & 0x2) {
        printf("IDT Index: %X\n", (err_code >> 3) & 0x1FFF);
    } else {
        if (err_code & 0x4) {
            printf("LDT Index: %X\n", (err_code >> 3) & 0x1FFF);
        } else {
            printf("GDT Index: %X\n", (err_code >> 3) & 0x1FFF);
        }
    }
}

/* Commands
    help <dump, test, info, kill, exit>       Prints information about each command
    dump <reg, pmm, vmm, heap, mmap, threads> Dumps information from the specified component
    test <pmm, vmm, heap>                     Runs unit tests on the specified components
    info                                      Displays Information about the Interrupt that triggered the IKD
    kill <thread index>                       Kills the displayed thread
    exit                                      Returns to normal execution (Only do this if the exception is resolved)
*/
static void run_command(uint32_t vector, const regs_t *r, bool is_err) {
    while (unicode_stack_top >= unicode_stack && *unicode_stack_top == ' ') {
        unicode_stack_top--;
    }

    uint8_t *ptr = unicode_stack;

    while (ptr <= unicode_stack_top && *ptr == ' ') {
        ptr++;
    }

    if (unicode_stack_top - ptr < 3) {
        printf("Invalid Command. Type 'help' for more info\n");
        return;
    }
    
    if (memcmp(ptr, "help", 4) == 0) {
        ptr += 4;
        if (ptr - 1 == unicode_stack_top) {
            printf("%s", help_descriptions[HELP]);
            return;
        }
        if (*ptr != ' ') {
            return;
        }
        ptr++;
        if (unicode_stack_top - ptr == 3) {
            if (memcmp(ptr, "dump", 4) == 0) {
                printf("%s", help_descriptions[DUMP]);
            } else if (memcmp(ptr, "test", 4) == 0) {
                printf("%s", help_descriptions[TEST]);
            } else if (memcmp(ptr, "info", 4) == 0) {
                printf("%s", help_descriptions[INFO]);
            } else if (memcmp(ptr, "exit", 4) == 0) {
                printf("%s", help_descriptions[EXIT]);
            } else if (memcmp(ptr, "kill", 4) == 0) {
                printf("%s", help_descriptions[KILL]);
            } else {
                printf("Invalid Arguments for Command: help\n");
            }
        } else {
            printf("Invalid Arguments for Command: help\n");
        }
    } else if (memcmp(ptr, "dump ", 5) == 0) {
        ptr += 5;
        if (unicode_stack_top - ptr == 2) {
            if (memcmp(ptr, "reg", 3) == 0) {
                printf("eax: %X | ecx: %X | edx: %X | ebx: %X\n", r->eax, r->ecx, r->edx, r->ebx);
                printf("esp: %X | ebp: %X | esi: %X | edi: %X\n", r->esp, r->ebp, r->esi, r->edi);
            } else if (memcmp(ptr, "pmm", 3) == 0) {
                read_free_blocks();
            } else if (memcmp(ptr, "vmm", 3) == 0) {
                printf("User Space Free Blocks:\n");
                read_user_space();
                printf("\nKernel Space Free Blocks:\n");
                read_kernel_space();
            } else {
                printf("Invalid Arguments for Command: dump\n");
            }
        } else if (unicode_stack_top - ptr == 3) {
            if (memcmp(ptr, "heap", 4) == 0) {
                read_heap();
            } else if (memcmp(ptr, "mmap", 4) == 0) {
                read_mmap();
            }
        } else if (unicode_stack_top - ptr == 6 && memcmp(ptr, "threads", 7) == 0) {
            read_threads();
        } else {
            printf("Invalid Arguments for Command: dump\n");
        }
    } else if (memcmp(ptr, "test ", 5) == 0) {
        ptr += 5;
        if (unicode_stack_top - ptr == 2) {
            if (memcmp(ptr, "pmm", 3) == 0) {
                printf("%s\n", (test_pmm() ? "Test Passed" : "Test Failed"));
            } else if (memcmp(ptr, "vmm", 3) == 0) {
                printf("%s\n", (test_vmm() ? "Test Passed" : "Test Failed"));
            }
        } else if (unicode_stack_top - ptr == 3 && memcmp(ptr, "heap", 4) == 0) {
            printf("Note: If the heap can't allocate 32, 8, and 16 bytes without requesting space,\nthe test will fail.\n\n");
            printf("%s\n", (test_heap() ? "Test Passed" : "Test Failed"));
        }
    } else if (unicode_stack_top - ptr == 3 && memcmp(ptr, "info", 4) == 0) {
        if (ptr + 3 != unicode_stack_top && *(ptr + 4) == ' ') {
            printf("Note: Proceeding Arguments Ignored\n");
        }
        printf("Interrupt Name: %s | Interrupt Vector: %d\n", interrupt_names[vector], vector);
        if (is_err) {
            if (vector >= 0xA && vector <= 0xD) {
                selector_err(r->err);
            } else if (vector == 0xE) {
                printf("Caused by a %s and a %s, while in %s\n", (r->err & 1 ? "Page Protection Violation" : "Non Present Page"), (r->err & 2 ? "Write Access" : "Read Access"), (r->err & 0x4 ? "User-land" : "Kernel-Land"));
            }
            printf("Error Code: %X\n", r->err);
            printf("Return Address: %X\n", r->eip);
        } else {
            printf("Return Address: %X\n", r->err);
        }
        printf("Kernel-Level Thread: %d\n", get_thread_index());
    } else if (memcmp(ptr, "kill ", 5) == 0) { //TODO: Add support for multi-digit indices with something like strtol
        ptr += 5;
        if (*ptr < '0' || *ptr > '9') {
            return;
        }
        if ((uint32_t)(*ptr - 48) == get_thread_index()) {
            terminal_restore(&ikd_terminal);
        }
        kill_thread(*ptr - 48);
    } else if (unicode_stack_top - ptr == 3 && memcmp(ptr, "exit", 4) == 0) {
        exit = true;
        return;
    } else {
        printf("Invalid Command. Type 'help' for more info\n");
    }
}

// Note: Input is designed for PS/2 Keyboard
void ikd_start(uint32_t vector, const regs_t *r, bool is_err) {
    terminal_save(&ikd_terminal);
    terminal_initialize();
    printf("Welcome to rOSes IKD (Internal Kernel Debugger). Type 'help' for options\n");
    printf("An Exception has Occurred: %s | Interrupt Vector: %d\n", interrupt_names[vector], vector);
    printf("$> ");
    for (uint8_t *ptr = unicode_stack; ptr <= unicode_stack_top; ptr++) {
        *ptr = 0;
    }
    unicode_stack_top = unicode_stack - 1;

    while (true) {
        if (exit) {
            exit = false;
            terminal_restore(&ikd_terminal);
            return;
        }
        while ((inb(0x64) & 0x1) == 0) {}
        uint16_t keycode = scan_to_key();
        outb(0x20, 0x20); // Send EOI for keypress
        if (keycode == 0xFF) {
            continue;
        }

        uint8_t unicode = process_keycode(keycode, (bool)((keycode >> 8) & 0xFF));

        if (((keycode >> 8) & 0xFF) == 0x1 || !unicode) {
            continue;
        }

        if (unicode == '\b') {
            if (unicode_stack_top < unicode_stack) {
                continue;
            }
            printf("\b");
            *unicode_stack_top = 0;
            unicode_stack_top--;
            continue;
        }
        printf("%c", unicode);

        if (unicode >= 'A' && unicode <= 'Z') {
            unicode += 0x20;
        }

        if (unicode == '\r') {
            run_command(vector, r, is_err);
            for (uint8_t *ptr = unicode_stack; ptr <= unicode_stack_top; ptr++) {
                *ptr = 0;
            }
            unicode_stack_top = unicode_stack - 1;
            printf("$> ");
            continue;
        }
        if (unicode_stack_top - unicode_stack < 39) {
            unicode_stack_top++;
            *unicode_stack_top = unicode;
        }
    }
}