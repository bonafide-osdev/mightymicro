//              ---- main.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

bool task_init(void){
	system.process = NULL;
	return queues_init() && arch_task_init();
}
