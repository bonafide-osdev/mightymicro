//              ---- x86-all.h ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "x86-int.h"
#include "x86-mm.h"
#include "x86-multiboot.h"
#include "x86-paging.h"

// (start.s calls these)
void entry(void) __attribute__((noreturn));
void smp_entry(void) __attribute__((noreturn));

void kernel_thread_entry(void); // (in thread_start.s)

void cpu_add(size_t id, u32 apic_id);

void kstack_started(void);
extern pointer *next_kstack; // the top of the stack that the next CPU starts with, or an interrupt
