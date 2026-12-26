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

.macro pushaq
	push rax
	push rbx
	push rcx
	push rdx
	push rbp
	push rdi
	push rsi
	push r8
	push r9
	push r10
	push r11
	push r12
	push r13
	push r14
	push r15
.endm

.macro popaq
	pop r15
	pop r14
	pop r13
	pop r12
	pop r11
	pop r10
	pop r9
	pop r8
	pop rsi
	pop rdi
	pop rbp
	pop rdx
	pop rcx
	pop rbx
	pop rax
.endm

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
isr_stub_32:
	pushaq
	call apic_timer_int
	popaq
	iretq
isr_no_err_stub 33
isr_no_err_stub 34
isr_no_err_stub 35
isr_no_err_stub 36
isr_no_err_stub 37
isr_no_err_stub 38
isr_no_err_stub 39
isr_no_err_stub 40
isr_no_err_stub 41
isr_no_err_stub 42
isr_no_err_stub 43
isr_no_err_stub 44
isr_no_err_stub 45
isr_no_err_stub 46
isr_no_err_stub 47

.section .data
.global isr_stub_table
isr_stub_table:
.set vector, 0
.rept 48
   .quad isr_stub_\+
   .set vector, vector + 1
.endr