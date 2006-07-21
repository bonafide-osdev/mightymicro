//              ---- system.c ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

system_t system;
__thread cpu_t *my_cpu;
__thread atomic_t my_cpu_id = 0;

bool system_init(void){
	system.process = NULL;
	lock_init(&system.process_l);
	system.cpu = NULL;
	system.cpu_c = 0;
	system.mem_size = 0;
	return arch_system_init();
}

// Start using a cpu (there's one so far)
bool cpu_init(void){
	my_cpu = system.cpu[0];
	return my_cpu != NULL;
}
