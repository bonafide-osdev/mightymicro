;                ---- gdt.inc ----
;  this source code (making up part of the MM kernel)
;  is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
;  this code is covered by the BGL (BFOS Global License)
; This is the GDT as included by the kernel. (The other processors have copies: see
; smp.c)

segment .data
gdtr :
   dw gdt_end-gdt-1      ; Length of the gdt
   dd gdt                      ; physical address of gdt
global gdt
gdt dd 0,0
code_gdt:                       ; Code descriptor 4Gb flat segment at 0000:0000h
   dw 0x0ffff
   dw 0x0000 
   db 0x00   
   db 0x09a  
   db 0x0cf  
   db 0x00   
data_gdt:                       ; Code descriptor 4Gb flat segment at 0000:0000h
   dw 0x0ffff
   dw 0x0000 
   db 0x00   
   db 0x092  
   db 0x0cf
   db 0x00 
code3_gdt:                       ; Code descriptor 4Gb flat segment at 0000:0000h (ring 3)
   dw 0x0ffff
   dw 0x0000 
   db 0x00   
   db 0x0Fa  
   db 0x0cf  
   db 0x00   
data3_gdt:                       ; Data descriptor 4Gb flat segment at 0000:0000h (ring 3)
   dw 0x0ffff
   dw 0x0000 
   db 0x00   
   db 0x0F2  
   db 0x0cf
   db 0x00 
tls_gdt:                         ; CPU-local storage
   dw 0xffff, 0
   db 0x00, 0x92
   db 0xcf
   db 0

tss_gdt:                         ; TSS (tss_init sets it up)
   dw 0, 0
   db 0x00, 0x89
   db 0x00
   db 0
gdt_end:
