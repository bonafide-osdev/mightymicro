; Interrupt handlers, and the IDT table itself.
; All of the work is now done by the C code
; (this file doesn't care what the interrupt does).

segment .text

global init_idt_asm
global init_ap_idt
global idt_set_permissions

extern interrupt_handler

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
	push dword i
	jmp main_interrupt_handler
%assign i i+1
%endrep
; The size of one IRQ handler
handler_size equ ($-handler_start)/256

main_interrupt_handler:
	; We're already on the running thread's kernel stack (the processor gets it
	; from the TSS, if it was a program's), so what it was doing can be saved
	; here. It's still there if the C code switches to another thread and back.
	; (This is an arch_stack_t: see bfos-arch-x86.h)
	pusha
	push ds
	push es
	push fs
	push gs

	; Use our own DS and ES, and GS (it's how we find this processor's own
	; variables: see start.s)
	mov ax, ss
	mov ds, ax
	mov es, ax
	mov ax, 0x28
	mov gs, ax
	cld

	; Clear ebp so backtraces work...
	xor ebp, ebp

	; Do our stuff
	push esp
	call interrupt_handler
	add esp, 4

	pop gs
	pop fs
	pop es
	pop ds
	popa

	add esp, 8 ; (the interrupt's number, and the error code)
	iret

; Here's the actual IDT loading code
init_idt_asm:
	; Fill in the IDT
	mov ecx, 0
	mov eax, handler_start
.loop:
	; Fill in the low 16 bits
	mov [idt_table + ecx * 8 + 0], ax
	ror eax, 16
	
	; Fill in the high 16 bits
	mov [idt_table + ecx * 8 + 6], ax
	ror eax, 16

	add eax, handler_size
	; After 256 entries this'll wrap around to 0
	inc cl
	jnz .loop

	lidt [idtr]
	ret

init_ap_idt:
	lidt [idtr]
	ret

segment .data
idtr:
	dw 0x7FF
	dd idt_table

align 16
; This is the interrupt handler table
idt_table:
%assign i 0
%rep 256
	dw 0
	; Start off as kernel-mode only, with the present bit unset
	dw 0x0008
	dw 0x0E00
	dw 0
%assign i i+1
%endrep

segment .text
; This one switches the permissions nybble of the interrupt
; void idt_set_permissions(u8 i, u8 perm)
idt_set_permissions:
	; Here's the interrupt number
	movzx eax, byte [esp + 4]
	; And this is the permissions byte
	movzx ecx, byte [esp + 8]

	; Get the address of the vector in the IDT
	lea eax, [idt_table + eax * 8]

	; We need to set the high 4 bits so shl by 4
	shl cl, 4
	and cl, 0xF0

	; Clear the top half
	and byte [eax + 5], 0xF

	; Set the top half
	or [eax + 5], cl
	
	ret
