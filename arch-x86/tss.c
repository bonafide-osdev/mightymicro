//              ---- tss.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

// The processor only gets a stack from these: threads are switched without them
static tss_t tss[MAX_CPUS];

void __attribute__((section("init"))) tss_init(void){
	tss_t *t = &tss[my_cpu_id];
	memset(t, 0, sizeof(tss_t));
	t->ss0 = 0x10;
	t->IO_map = sizeof(tss_t); // (there isn't one)

	gdt_descriptor *d = &tss_area[my_cpu_id];
	d->limit1 = sizeof(tss_t) - 1;
	d->gran_lim2 = 0;
	d->base3 = (pointer)t & 0xFFFF;
	d->base2 = ((pointer)t >> 16) & 0xFF;
	d->base1 = (pointer)t >> 24;
	d->access = 0x89; // (not in use)
	__asm__ volatile("ltr %%ax" : : "a"(tss_offset + my_cpu_id * sizeof(gdt_descriptor)));
}

void tss_set_stack(pointer stack){
	tss[my_cpu_id].esp0 = stack;
}
