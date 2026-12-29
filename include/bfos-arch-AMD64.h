//              ---- bfos-arch-AMD64.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

// How the kernel uses its addresses. gcc wants it to be in the last 2 gig. (What
// initldr maps is in the last 2 gig too, or see its arch-AMD64.h)
#define KERNEL_START 0xFFFF800000000000 // what's from here on is the kernel's, in every process
#define USER_STOP 0x100000000 // (there's a bit for each page of it: see mm/user.c)
#define WINDOW 0xFFFFC00000000000 // two pages for paging.c to use
#define HEAP_START (WINDOW + 0x400000)
#define HEAP_STOP (WINDOW + 0x40000000)
#define PAGE_TABLES 0xFFFF800000000000 // where all the page tables are

// The page tables (see paging.c)
#define LEVELS 4
#define LEVEL_BITS 9 // how much of an address each level is for
#define ADDRESS_MASK 0xFFFFFFFFFFFF // and how much of it all of them are (the rest is copies of the last bit)
// What to make them for before there are any processes: initldr has made the others
#define KERNEL_TABLES_START WINDOW
#define KERNEL_TABLES_STOP HEAP_STOP

// What's known about physical memory (see phys.c)
#define MAX_PHYS 0xFFFFFFFF // the last address that there can be (that's all that initldr looks for)
#define PHYS_REF_SIZE 0x400000 // how big the counts would be, for all of that
#define PHYS_STACK_SIZE 0x800000 // and the stack (it ends on a multiple of this)

typedef struct arch_stack_s {
	// This is a little task stack. The things here are what get
	// pushed on by the interrupt handlers.

	// Don't change the order! It's pushed on like this by the code
	// in interrupts.s.

	// Stuff the handler pushes
	u64 r15;
	u64 r14;
	u64 r13;
	u64 r12;
	u64 r11;
	u64 r10;
	u64 r9;
	u64 r8;
	u64 rbp;
	u64 rdi;
	u64 rsi;
	u64 rdx;
	u64 rcx;
	u64 rbx;
	u64 rax;
	u64 interrupt;

	// Stuff the processor pushes
	u64 error;
	u64 rip;
	u64 cs;
	u64 rflags;
	u64 rsp;
	u64 ss;
} arch_stack_t;

// Programs print to this I/O port, which only bochs and qemu have
#define DEBUG_PORT 0xE9
#define TSS_PORTS (DEBUG_PORT / 8 + 2) // (the last byte has to be all 1s)

typedef struct tss_s {
	u32 ign0;
	u64 sp0;
	u64 rsp1;
	u64 rsp2;
	u64 ign1;
	u64 ist[7];
	u64 ign2;
	u16 ign3;
	u16 IO_map; // where ports is
	u8 ports[TSS_PORTS]; // a bit for each I/O port: 0 is that any program can use it. (After the end is none of them)
} __attribute__((packed)) tss_t;

#include "bfos-arch-pc.h"
