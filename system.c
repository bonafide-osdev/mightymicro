//              ---- system.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

system_t system;

bool system_init(void){
	system.process = NULL;
	lock_init(&system.process_l);
	system.mem_size = 0;
	system.time = 0; // (arch_system_init might know better)
	return arch_system_init();
}

void time_tick(u8 irq){
	(void)irq;
	system.time++;
	sched_tick(); // (wake up what's been asleep for long enough)
	arch_tick();
	yield(); // and let something else run
}
