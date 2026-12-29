;                ---- start.s ----
;  this source code (making up part of the MM kernel)
;  is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
;  this code is covered by the BGL (BFOS Global License)

; This is the start address for the kernel
global start
global smp_start

; The start of the BSS
extern edata
; and of what can be written to
extern sdata
; One byte after the end of the BSS
extern end

; The functions we call
extern entry
extern smp_entry

extern mb_info
extern cpu_vars

bits 64
default rel

%define MSR_GS_BASE 0xC0000101
%define MSR_KERNEL_GS_BASE 0xC0000102

; OK, initldr needs this ... (it maps the kernel where it's linked)
segment .init_header
global initldr_header
initldr_header:
dq 0x64646464141110D7
dq initldr_header
dq initldr_header
dq sdata
dq edata
dq end
dq start
dq smp_start

segment .text

; The function that gets called to start the kernel. Paging's on, and there's a
; stack
start:
	cli
	mov [mb_info], rbx
	mov r12d, 1
	jmp both
; and the other processors (at the same time). They each have a stack too, but
; don't have their own variables until smp_entry has found out which one it is
smp_start:
	cli
	xor r12d, r12d
both:
	lgdt [gdtr]
	lea rax, [newgdt]
	push 0x08
	push rax
	o64 retf
newgdt:
	mov ax, 0x10
	mov ds, ax
	mov es, ax
	mov ss, ax
	xor eax, eax
	mov fs, ax
	mov gs, ax

	; Where gs is comes from a register here, and not the GDT. There's
	; another one, which swapgs swaps with it: that's the program's
	xor edx, edx
	mov ecx, MSR_KERNEL_GS_BASE
	wrmsr

	; Switch on the cache if it's not on already...
	mov rax, cr0
	and eax, 0x9fffffff
	; ...and turn on FPU exceptions as well. (And the kernel mustn't write to
	; read-only pages)
	or eax, 0x10020
	mov cr0, rax

	; Clear rbp so backtraces work properly
	xor ebp, ebp

	; Are we the BP?
	test r12d, r12d
	jz ap

	; Set up its own variables...
	lea rax, [cpu_vars]
	mov rdx, rax
	shr rdx, 32
	mov ecx, MSR_GS_BASE
	wrmsr

	call entry ; (it doesn't return, but backtraces look for where it would)
ap:
	call smp_entry

; The GDT. (The other processors have copies: see smp.c). The addresses and sizes in
; it aren't used here, other than the TSS's
segment .data
gdtr:
	dw gdt_end - gdt - 1
	dq gdt
align 8
global gdt
gdt:
	dq 0
	dq 0x00AF9A000000FFFF ; 0x08: code
	dq 0x00CF92000000FFFF ; 0x10: data
	dq 0x00AFFA000000FFFF ; 0x18: programs' code
	dq 0x00CFF2000000FFFF ; 0x20: programs' data
	dq 0
	dq 0, 0 ; the TSS (tss_init sets it up)
gdt_end:
