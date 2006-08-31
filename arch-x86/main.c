//              ---- main.c ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

// (cpus are found before there's memory to allocate)
#define MAX_CPUS 16
static cpu_t cpus[MAX_CPUS];
static cpu_t *cpu_list[MAX_CPUS];

// Add a cpu to the system's list. The one that starts the others is first
void __attribute__((section("init"))) cpu_add(size_t id, u32 apic_id){
	if(id >= MAX_CPUS) return;
	cpus[id].id = id;
	cpus[id].apic_id = apic_id;
	cpu_list[id] = &cpus[id];
	system.cpu = cpu_list;
	if(system.cpu_c <= id) system.cpu_c = id + 1;
}

// start.s jumps the BP to here
void __attribute__((section("init"))) entry(void){
	kstack_started();
	arch_int_init();
	main();
	halt();
}

// start.s jumps the AP's here
void smp_entry(void){
	arch_int_init();
	halt();
}

void halt(void){
	while(1) __asm__ volatile("cli; hlt");
}

bool __attribute__((section("init"))) arch_system_init(void){
	system.k_virt_start = 0x400000;
	system.k_virt_stop = 0x7800000; // (what mm_phys_init uses is after it)
	system.u_virt_start = 0x8000000;
	system.u_virt_stop = 0xFFC00000; // (the page tables are after it)
	return mm_phys_init_first() && paging_init() && mm_phys_init();
}
