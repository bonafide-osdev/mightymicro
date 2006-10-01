//              ---- main.c ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

// start.s jumps the BP to here
void __attribute__((section("init"))) entry(void){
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

#define MAX_CPUS 16
static cpu_t cpus[MAX_CPUS];
static cpu_t *cpu_list[MAX_CPUS];

// Make the system's list of cpus. The one that's running is first
static void __attribute__((section("init"))) find_cpus(void){
	system.cpu = cpu_list;
	system.cpu_c = 1;
	for(size_t i = 0; i < mb_info->cpuc; i++){
		size_t id = 0;
		if(!mb_info->cpus[i].boot){
			if(system.cpu_c >= MAX_CPUS) continue;
			id = system.cpu_c++;
		}
		cpus[id].id = id;
		cpus[id].apic_id = mb_info->cpus[i].id;
		cpu_list[id] = &cpus[id];
	}
}

bool __attribute__((section("init"))) arch_system_init(void){
	system.k_virt_start = 0xF8400000;
	system.k_virt_stop = 0xFE000000; // (the kernel is there, then what initldr mapped)
	system.u_virt_start = 0x8000000;
	system.u_virt_stop = KERNEL_START;
	system.arch.apic_addr = mb_info->apic;
	system.arch.ioapic_addr = mb_info->ioapic;
	find_cpus();
	return mm_phys_init() && paging_init();
}
