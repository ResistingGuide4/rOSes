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

.extern piti
.global switch_tasks
switch_tasks: # void switch_tasks(struct tcb *thread)
   # Save previous task's state

   # Notes:
   #  For System V, RAX, RDI, RSI, RDX, RCX, R8, R9, R10, & R11 are already saved by the caller and don't need to be saved again
   #  EIP is already saved on the stack by the caller's "CALL" instruction
   #  The task isn't able to change CR3 so it doesn't need to be saved
   #  Segment registers are constants (while running kernel code) so they don't need to be saved

	push rbx
	push rbp
	push r12
	push r13
	push r14
	push r15

	# Load next task's state
   	mov  rsi, rdi               # esi = next task's thread control block argument
	mov rdi, [rip + current_task_TCB]   # edi = address of the previous task's thread control block
   	mov [rip + current_task_TCB], rsi   # Current task's TCB is the next task TCB

   	mov [rdi + 8], rsp          # Update esp on the previous task's TCB

   	mov  rsp, [rsi + 8]          # Load ESP for next task's kernel stack from the thread's TCB
   	mov  rbx, [rsi]              # ebx = address for the top of the next task's kernel stack
   	call get_tss
   	mov [rax+4],rbx              # Adjust the ESP0 field in the TSS (used by CPU for for CPL=3 -> CPL=0 privilege level changes)
   	mov  rax,[rsi+16]            # eax = address of page directory for next task
   	mov  rcx, cr3                # ecx = previous task's virtual address space

	cmp rax, 0x0
	je .doneVAS
   	cmp rax,rcx                  # Does the virtual address space need to be changed?
   	je .doneVAS                  # no, virtual address space is the same, so don't reload it and cause TLB flushes
   	mov cr3, rax                 # yes, load the next task's virtual address space
.doneVAS:
   	mov al, [rip + piti]
   	cmp al, 0x1
   	jne .exit
   	call apic_eoi
   	mov BYTE PTR [rip + piti], 0x0
.exit:
	pop r15
	pop r14
	pop r13
	pop r12
	pop rbp
	pop rbx

	sti
   	ret                          # Load next task's EIP from its kernel stack

.global kill_switch_tasks
kill_switch_tasks: # void kill_switch_tasks(struct tcb *thread)
	# Load next task's state
   	mov rsi, rdi                 # esi = next task's thread control block argument
	mov rdi, [rip + current_task_TCB]   # edi = address of the previous task's thread control block
   	mov [rip + current_task_TCB], rsi   # Current task's TCB is the next task TCB

   	mov  rsp, [rsi + 8]          # Load ESP for next task's kernel stack from the thread's TCB
   	mov  rbx, [rsi]              # ebx = address for the top of the next task's kernel stack
   	call get_tss
   	mov [rax+4],rbx              # Adjust the ESP0 field in the TSS (used by CPU for for CPL=3 -> CPL=0 privilege level changes)
   	mov  rax,[rsi+16]            # eax = address of page directory for next task
   	mov  rcx, cr3                # ecx = previous task's virtual address space

	cmp rax, 0x0
	je .done
   	cmp rax,rcx                  # Does the virtual address space need to be changed?
   	je .done                     # no, virtual address space is the same, so don't reload it and cause TLB flushes
   	mov cr3, rax                 # yes, load the next task's virtual address space
.done:
	call kill_thread_ptr
	pop r15
	pop r14
	pop r13
	pop r12
	pop rbp
	pop rbx
	
	sti                          # Set interrupts in case this was called from the ikd

	ret                          # Load next task's EIP from its kernel stack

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
	mov rdi, 0x1
	call switch_thread
	popaq
	iretq
isr_stub_33:
	pushaq
	call PS2_keypress_handler
	popaq
	iretq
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