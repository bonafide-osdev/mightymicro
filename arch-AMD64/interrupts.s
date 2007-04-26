; Interrupt handlers, and the IDT table itself.
; All of the work is now done by the C code
; (this file doesn't care what the interrupt does).

bits 64
default rel

segment .text

global init_idt_asm
global init_ap_idt
global idt_set_permissions

extern interrupt_handler

%define MSR_GS_BASE 0xC0000101

%macro do_error_code 1
	; Oh no! Some interrupts have error codes. Push something if
	; our one doesn't.
%if %1 == 0x8 || (%1 >= 0xA && %1 <= 0xE) || %1 == 0x11
	nop
	nop
%else
	push byte 0
%endif
%endmacro

; This is an array of 256 interrupt handlers, of any kind
handler_start:
%assign i 0
%rep 256
	do_error_code i
	push strict dword i
	jmp near main_interrupt_handler
%assign i i+1
%endrep
; The size of one IRQ handler
handler_size equ ($-handler_start)/256

main_interrupt_handler:
	; We're already on the running thread's kernel stack (the processor gets it
	; from the TSS, if it was a program's), so what it was doing can be saved
	; here. It's still there if the C code switches to another thread and back.
	; (This is an arch_stack_t: see bfos-arch-AMD64.h. The processor starts
	; on a multiple of 16, and then so is this)
	push rax
	push rbx
	push rcx
	push rdx
	push rsi
	push rdi
	push rbp
	push r8
	push r9
	push r10
	push r11
	push r12
	push r13
	push r14
	push r15

	; gs is how we find this processor's own variables, but if it was a program's
	; running then gs is the program's: swap them. ebx is whether we have.
	xor ebx, ebx
	cmp dword [rsp + 15 * 8], 2
	je .nmi
	test byte [rsp + 18 * 8], 3 ; (the bottom of cs)
	jz .ours
.swap:
	swapgs
	inc ebx
.ours:
	cld

	; Clear rbp so backtraces work...
	xor ebp, ebp

	; Do our stuff
	mov rdi, rsp
	call interrupt_handler

	test ebx, ebx
	jz .back
	swapgs
.back:
	pop r15
	pop r14
	pop r13
	pop r12
	pop r11
	pop r10
	pop r9
	pop r8
	pop rbp
	pop rdi
	pop rsi
	pop rdx
	pop rcx
	pop rbx
	pop rax

	add rsp, 16 ; (the interrupt's number, and the error code)
	iretq

; This one can happen in here, before gs has been swapped, or after it's been swapped
; back. So look at which it is: only the kernel's address has the top bit set
.nmi:
	mov ecx, MSR_GS_BASE
	rdmsr
	test edx, edx
	js .ours
	jmp .swap

; Here's the actual IDT loading code
init_idt_asm:
	; Fill in the IDT
	lea rdx, [idt_table]
	lea rax, [handler_start]
	mov ecx, 256
.loop:
	mov [rdx + 0], ax ; the low 16 bits
	mov r8, rax
	shr r8, 16
	mov [rdx + 6], r8w
	shr r8, 16
	mov [rdx + 8], r8d
	add rax, handler_size
	add rdx, 16
	dec ecx
	jnz .loop
init_ap_idt:
	lidt [idtr]
	ret

; This one switches the permissions nybble of the interrupt
; void idt_set_permissions(int i, int perm)
idt_set_permissions:
	movzx edi, dil
	shl edi, 4
	lea rax, [idt_table]
	shl esi, 4
	and byte [rax + rdi + 5], 0xF
	or [rax + rdi + 5], sil
	ret

segment .data
idtr:
	dw 256 * 16 - 1
	dq idt_table

align 16
; This is the interrupt handler table
idt_table:
%rep 256
	dw 0
	; Start off as kernel-mode only, with the present bit unset
	dw 0x0008
	dw 0x0E00
	dw 0
	dd 0
	dd 0
%endrep
