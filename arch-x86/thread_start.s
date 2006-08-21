;                ---- thread_start.s ----
;  this source code (making up part the MM kernel)
;  is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
;  this code is covered by the BGL (BFOS Global License)

; The entry point for a kernel-mode thread.

segment .text

extern finish_context_switch
extern thread_delete_self
extern printf
extern halt

global kernel_thread_entry
kernel_thread_entry:
	; Clear EBP, so backtraces will be sensible.
	xor ebp, ebp

	; (the queues are still locked)
	call finish_context_switch

	; We have the thread pointer on the stack, then the entry function.
	; Pop the entry function, then call it with the thread pointer
	; as a parameter.
	pop eax
	call eax

	call thread_delete_self

	; Should never get here.
	push error_message
	call printf
	call halt

segment .rodata
error_message db 'kernel_thread_entry: thread_delete_self returned', 10, 0
