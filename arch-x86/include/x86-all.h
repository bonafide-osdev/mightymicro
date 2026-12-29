//              ---- x86-all.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "x86-cpuid.h"
#include "x86-fpu.h"
#include "x86-int.h"
#include "x86-mm.h"
#include "x86-multiboot.h"
#include "x86-paging.h"
#include "x86-smp.h"
#include "x86-tasks.h"

#define MAX_CPUS 16

// (start.s calls these)
void entry(void) __attribute__((noreturn));
void smp_entry(void) __attribute__((noreturn));

// (in screen.c, with OUT_SCREEN)
bool screen_init(void);
void screen_output(char c);

// (in thread_start.s)
void kernel_thread_entry(void);
void user_thread_entry(void);
