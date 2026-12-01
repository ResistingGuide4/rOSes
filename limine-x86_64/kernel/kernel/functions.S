.intel_syntax noprefix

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