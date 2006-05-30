//              ---- main.c ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

int main(void){
	debug_printf("MM (mighty micro), a kernel for BFOS\nStarting up\n");
	debug_printf("Starting system ... ");
	if(!system_init()){
		debug_printf("FAILED\n");
		return -1;
	}
	debug_printf("OK\n");
	debug_printf("Starting MM ... ");
	if(!mm_init()){
		debug_printf("FAILED\n");
		return -1;
	}
	debug_printf("OK\n");
	debug_printf("Starting Tasking ... ");
	if(!task_init()){
		debug_printf("FAILED\n");
		return -1;
	}
	debug_printf("OK\n");
	debug_printf("Starting Caps ... ");
	if(!cap_init()){
		debug_printf("FAILED\n");
		return -1;
	}
	debug_printf("OK\n");
	return 0;
}
