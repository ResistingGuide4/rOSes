.intel_syntax noprefix

.section .text
.global reloadSegments
reloadSegments:
   # Reload CS register containing code selector:
   push 0x08
   lea  rax, [rip + .reload_CS]
   push rax
   retfq
.reload_CS:
   # Reload data segment registers:
   mov  ax, 0x10 # 0x10 is a stand-in for your data segment
   mov  ds, ax
   mov  es, ax
   mov  fs, ax
   mov  gs, ax
   mov  ss, ax
   ret

# Create ISRs
.macro isr_err_stub vector
isr_stub_\vector:
	call exception_handler
	iretq
.endm

.macro isr_no_err_stub vector
isr_stub_\vector:
	call exception_handler
	iretq
.endm

isr_no_err_stub 0
isr_no_err_stub 1
isr_no_err_stub 2
isr_no_err_stub 3
isr_no_err_stub 4
isr_no_err_stub 5
isr_no_err_stub 6
isr_no_err_stub 7
isr_err_stub    8
isr_no_err_stub 9
isr_err_stub    10
isr_err_stub    11
isr_err_stub    12
isr_err_stub    13
isr_err_stub    14
isr_no_err_stub 15
isr_no_err_stub 16
isr_err_stub    17
isr_no_err_stub 18
isr_no_err_stub 19
isr_no_err_stub 20
isr_no_err_stub 21
isr_no_err_stub 22
isr_no_err_stub 23
isr_no_err_stub 24
isr_no_err_stub 25
isr_no_err_stub 26
isr_no_err_stub 27
isr_no_err_stub 28
isr_no_err_stub 29
isr_err_stub    30
isr_no_err_stub 31

.section .data
.global isr_stub_table
isr_stub_table:
.irp vector, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31
   .quad isr_stub_\vector
.endr