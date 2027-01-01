//              ---- main.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

// start.s calls this on the BP
void __attribute__((section("init"))) entry(void){
	arch_int_init();
	main();
	halt();
}

void halt(void){
	while(1) __asm__ volatile("cli; hlt");
}

static cpu_t cpus[MAX_CPUS];
static cpu_t *cpu_list[MAX_CPUS];

// Make the system's list of cpus. The one that's running is first
static void __attribute__((section("init"))) find_cpus(void){
	system.cpu = cpu_list;
	system.cpu_c = 1;
	bool only_one = false; // (the boot menu can ask for that, with a module called this)
	for(size_t i = 0; i < mb_info->modc; i++){
		only_one = only_one || strcmp(mb_info->mods[i].name, "one-processor") == 0;
	}
	for(size_t i = 0; i < mb_info->cpuc; i++){
		size_t id = 0;
		if(!mb_info->cpus[i].boot){
			if(only_one || system.cpu_c >= MAX_CPUS) continue;
			id = system.cpu_c++;
		}
		cpus[id].id = id;
		cpus[id].apic_id = mb_info->cpus[i].id;
		cpu_list[id] = &cpus[id];
	}
}

bool __attribute__((section("init"))) arch_system_init(void){
	system.k_virt_start = HEAP_START;
	system.k_virt_stop = HEAP_STOP;
	system.u_virt_start = 0x400000;
	system.u_virt_stop = USER_STOP;
	system.arch.apic_addr = mb_info->apic;
	system.arch.ioapic_addr = mb_info->ioapic;
	find_cpus();
	init_time();
	return mm_phys_init() && paging_init();
}

// Keep what initldr said about the modules (which are still where it left them)
static bool find_modules(void){
	system.mod_c = 0;
	system.mods = (mod_t *)mm_malloc(sizeof(mod_t) * (mb_info->modc + 1)); // (there might be none)
	if(system.mods == NULL) return false;
	for(size_t i = 0; i < mb_info->modc; i++){
		mod_t *mod = &system.mods[i];
		size_t size = strlen(mb_info->mods[i].name) + 1;
		mod->start = mb_info->mods[i].module_start;
		mod->end = mb_info->mods[i].module_end;
		mod->name = (char *)mm_malloc(size);
		if(mod->name == NULL) return false;
		memcpy(mod->name, mb_info->mods[i].name, size);
		system.mod_c++;
	}
	return true;
}

extern char initldr_header[], einit[]; // (the start and end of what's only for starting)

bool arch_cleanup(void){
	if(!find_modules()) return false;
	debug_printf("Freed %u pages of data memory\n", (unsigned)paging_free_info());
	mb_info = NULL;
	size_t pages = 0;
	for(pointer i = (pointer)initldr_header; i < (pointer)einit; i += PAGE_SIZE){
		paging_unmap(i);
		pages++;
	}
	debug_printf("Freed %u pages of init code\n", (unsigned)pages);
	return true;
}
