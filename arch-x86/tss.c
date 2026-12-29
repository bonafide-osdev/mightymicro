//              ---- tss.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

// The processor only gets a stack from these: threads are switched without them
static tss_t tss[MAX_CPUS];

void gdt_set_base(gdt_descriptor *d, pointer base){
	d->base3 = base & 0xFFFF;
	d->base2 = (base >> 16) & 0xFF;
	d->base1 = base >> 24;
}

void tss_init(void){
	tss_t *t = &tss[my_cpu_id];
	memset(t, 0, sizeof(tss_t));
#ifdef ARCH_x86
	t->ss0 = 0x10;
#endif
	t->IO_map = __builtin_offsetof(tss_t, ports);
	memset(t->ports, 0xFF, sizeof(t->ports));
	t->ports[DEBUG_PORT / 8] &= ~(1 << DEBUG_PORT % 8);

	gdt_descriptor *d = &my_gdt()[GDT_TSS];
	d->limit1 = sizeof(tss_t) - 1;
	d->gran_lim2 = 0;
	gdt_set_base(d, (pointer)t);
	d->access = 0x89; // (not in use)
#ifdef ARCH_AMD64 // (the rest of the address is in the next one)
	*(u64 *)&d[1] = (pointer)t >> 32;
#endif
	__asm__ volatile("ltr %%ax" : : "a"(GDT_TSS * sizeof(gdt_descriptor)) : "memory");
}

void tss_set_stack(pointer stack){
	tss[my_cpu_id].sp0 = stack;
}
