//              ---- main.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

process_t *kernel_process;

bool task_init(void){
	system.process = NULL;
	if(!queues_init() || !arch_task_init()){
		return false;
	}
	kernel_process = process_create("the kernel");
	return kernel_process != NULL;
}
