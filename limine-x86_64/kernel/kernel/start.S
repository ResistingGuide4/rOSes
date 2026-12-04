.intel_syntax noprefix

.extern kernel_stack_top
.global _start
_start:
	mov rsp, QWORD PTR [rip + kernel_stack_top]
	call kmain