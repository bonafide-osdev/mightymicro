//              ---- x86-fpu.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

bool fpu_init(void);
void fpu_init_cpu(void); // (for the other processors)
// Call these before and after switching threads
void fpu_save(void);
void fpu_restore(void);
void fpu_use(void); // interrupt 7: the running thread hasn't used it before
void fpu_fault(void); // interrupts 0x10 and 0x13: it's done something wrong with it
