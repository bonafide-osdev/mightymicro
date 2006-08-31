;                ---- helpers.s ----
;  this source code (making up part the MM kernel)
;  is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
;  this code is covered by the BGL (BFOS Global License)

global init_paging_asm
global resetpg
global write_cr3

segment .text

; void init_paging_asm(void): switch on paging
init_paging_asm:
	; eax is saved by gcc
	mov eax,cr0
	or eax,0x80010000	; (and the kernel mustn't write to read-only pages)
	mov cr0,eax
	jmp 0x8:.blah
.blah:
	ret

; void resetpg(pointer addr)
resetpg:
	mov ecx, [esp + 4]
	invlpg [ecx]
	ret

; void write_cr3(pointer cr3)
write_cr3:
	mov eax, [esp + 4]
	mov cr3, eax
	jmp 0x8:.Blah
.Blah:
	ret
