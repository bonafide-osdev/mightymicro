;                ---- thread_start.s ----
;  this source code (making up part of the MM kernel)
;  is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
;  this code is covered by the BGL (BFOS Global License)

bits 64

segment .text

extern finish_context_switch
extern thread_delete_self
extern printf
extern halt

; The entry point for a thread of a program: what iret needs is on its stack.
global user_thread_entry
user_thread_entry:
	; (the queues are still locked. C wants the stack aligned to 16 bytes)
	sub rsp, 8
	call finish_context_switch
	add rsp, 8

	; Nothing of the kernel's is for it to see
	xor eax, eax
	xor ebx, ebx
	xor ecx, ecx
	xor edx, edx
	xor esi, esi
	xor edi, edi
	xor ebp, ebp
	xor r8d, r8d
	xor r9d, r9d
	xor r10d, r10d
	xor r11d, r11d
	xor r12d, r12d
	xor r13d, r13d
	xor r14d, r14d
	xor r15d, r15d
	swapgs ; (see interrupts.s)
	iretq

; The entry point for a kernel-mode thread.
global kernel_thread_entry
kernel_thread_entry:
	; Clear rbp, so backtraces will be sensible.
	xor ebp, ebp

	; (the queues are still locked)
	call finish_context_switch

	; We have the thread pointer on the stack, then the entry function.
	; Pop the entry function, then call it with the thread pointer
	; as a parameter.
	pop rax
	pop rdi
	call rax

	call thread_delete_self

	; Should never get here.
	mov rdi, error_message
	xor eax, eax
	call printf
	call halt

segment .rodata
error_message db 'kernel_thread_entry: thread_delete_self returned', 10, 0
