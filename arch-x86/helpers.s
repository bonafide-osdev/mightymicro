;                ---- helpers.s ----
;  this source code (making up part of the MM kernel)
;  is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
;  this code is covered by the BGL (BFOS Global License)

global resetpg
global write_cr3

segment .text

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
