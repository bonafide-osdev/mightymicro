//              ---- x86-multiboot.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

// What initldr says (it has these in arch-x86.h)

typedef struct mb_cpu_s {
	pointer id; // its apic's
	pointer flags; // cpuid flags
	pointer stack; // the top of the stack that initldr starts it with
	u8 boot; // != 0 means boot processor, == 0 means ap (ie !boot)
} mb_cpu_t;

typedef struct module_s {
	pointer module_start;
	pointer module_end;
	char * name;
} module_t;

struct multiboot_s {
	pointer phys_stack; // the free pages (see phys.c)
	pointer phys_ref; // how many references there are to each page
	pointer kpgdir; // the page directory
	size_t cpuc;
	mb_cpu_t *cpus;
	size_t modc;
	module_t *mods; // (the kernel isn't one of these)
	pointer apic; // 0 if there isn't one
	pointer ioapic;
	u8 irq_redirect[16]; // which pin of the ioapic each irq is on
};

extern struct multiboot_s * mb_info;
