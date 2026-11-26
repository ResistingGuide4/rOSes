#ifndef IKD_H
#define IKD_H 1

#include <stdint.h>
#include <stdbool.h>
#include <kernel/tty.h>

typedef struct  {
    uint32_t edi;
    uint32_t esi;
    uint32_t ebp;
    uint32_t esp;
    uint32_t ebx;
    uint32_t edx;
    uint32_t ecx;
    uint32_t eax;
    uint32_t err; // Note: This value corresponds to EIP if there is no error code
    uint32_t eip;
} regs_t;

typedef enum {
    HELP,
    DUMP,
    TEST,
    INFO,
    EXIT,
    KILL
} command_t;

void ikd_start(uint32_t vector, const regs_t *r, bool is_err);

#endif