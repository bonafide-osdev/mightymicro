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

; OK, initldr needs this ... (it maps the kernel where it's linked)
segment .init_header
global initldr_header
initldr_header:
dd 0x141110D7
dd initldr_header
dd initldr_header
dd sdata
dd edata
dd end
dd start
dd smp_start

segment .text

; The function that gets called to start the kernel. Paging's on, and there's a
; stack
start:
	cli
	mov [mb_info], ebx
	mov eax, 0x10111D8
	lgdt [gdtr]
	jmp 0x08:newgdt
; and the other processors (at the same time). They each have a stack too, but
; don't have their own variables until smp_entry has found out which one it is
smp_start:
	cli
	mov eax, 0
	lgdt [gdtr]
	jmp 0x08:newgdt
newgdt:
	mov bx, 0x10
	mov ds, bx
	mov es, bx
	mov fs, bx
	mov ss, bx

	; Switch on the cache if it's not on already...
	mov ebx, cr0
	and ebx, 0x9fffffff
	; ...and turn on FPU exceptions as well. (And the kernel mustn't write to
	; read-only pages)
	or ebx, 0x10020
	mov cr0, ebx
	
	; Clear ebp so backtraces work properly
	xor ebp, ebp
	
	; Are we the BP?
	cmp eax, 0x10111D8
	jne ap

	; Set up its own variables...
	mov ebx, cpu_vars
	mov ecx, 5
	mov edx, gdt
	call set_gdt_base
	mov bx, 0x28
	mov gs, bx

	call entry ; (it doesn't return, but backtraces look for where it would)
ap:
	call smp_entry

; Set a GDT entry to some base
; Input: EBX = base, EDX = gdt address, ECX = index. Destroys EBX.
set_gdt_base:
	mov word [edx + ecx * 8 + 2], bx
	shr ebx, 16
	mov byte [edx + ecx * 8 + 4], bl
	mov byte [edx + ecx * 8 + 7], bh
	ret

%include "arch-x86/gdt.inc"
