//              ---- bfos-arch-x86.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

// How the kernel uses its addresses (initldr maps it, and what's after it)
#define KERNEL_START 0xF8000000 // what's from here on is the kernel's, in every process
#define USER_STOP KERNEL_START
#define WINDOW KERNEL_START // two pages for paging.c to use
#define HEAP_START 0xF8400000
#define HEAP_STOP 0xFE000000 // (the kernel is there, then what initldr mapped)
#define PAGE_TABLES 0xFFC00000 // where all the page tables are (the page directory is the last one)

// The page tables (see paging.c)
#define LEVELS 2
#define LEVEL_BITS 10 // how much of an address each level is for
#define ADDRESS_MASK 0xFFFFFFFF // and how much of it all of them are
// What to make them for before there are any processes: all of the kernel's
#define KERNEL_TABLES_START KERNEL_START
#define KERNEL_TABLES_STOP PAGE_TABLES

// What's known about physical memory (see phys.c)
#define MAX_PHYS 0xFFFFFFFF // the last address that there can be
#define PHYS_REF_SIZE 0x400000 // how big the counts would be, for all of that
#define PHYS_STACK_SIZE 0x400000 // and the stack (it ends on a multiple of this)

typedef struct arch_stack_s {
	// This is a little task stack. The things here are what get
	// pushed on by the interrupt handlers.

	// Don't change the order! It's pushed on like this by the code
	// in interrupts.s.

	// Stuff the handler pushes
	u32 gs;
	u32 fs;
	u32 es;
	u32 ds;
	u32 edi;
	u32 esi;
	u32 ebp;
	u32 orig_esp;
	u32 ebx;
	u32 edx;
	u32 ecx;
	u32 eax;
	u32 interrupt;

	// Stuff the processor pushes
	u32 error;
	u32 eip;
	u32 cs;
	u32 eflags;
	u32 esp;
	u32 ss;
} arch_stack_t;

// Programs print to this I/O port, which only bochs and qemu have
#define DEBUG_PORT 0xE9
#define TSS_PORTS (DEBUG_PORT / 8 + 2) // (the last byte has to be all 1s)

typedef struct tss_s {
	u32 prev;
	u32 sp0;
	u32 ss0;
	u32 esp1;
	u32 ss1;
	u32 esp2;
	u32 ss2;
	u32 cr3;
	u32 eip;
	u32 eflags;
	u32 eax;
	u32 ecx;
	u32 edx;
	u32 ebx;
	u32 esp;
	u32 ebp;
	u32 esi;
	u32 edi;
	u32 es;
	u32 cs;
	u32 ss;
	u32 ds;
	u32 fs;
	u32 gs;
	u32 LDT;
	u16 trap;
	u16 IO_map; // where ports is
	u8 ports[TSS_PORTS]; // a bit for each I/O port: 0 is that any program can use it. (After the end is none of them)
} __attribute__((packed)) tss_t;

#include "bfos-arch-pc.h"
