//              ---- system.c ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

system_t system;

bool system_init(void){
	system.process = NULL;
	system.process_c = 0;
	release_lock(&system.process_l);
	system.cpu = NULL;
	system.cpu_c = 0;
	system.mem_size = 0;
	return arch_system_init();
}
