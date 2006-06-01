//              ---- main.c ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

static void thread(thread_t * t){
	for(int i = 0; i < 3; i++){
		debug_printf("In thread %p (%i)\n", (void *)t, i);
		yield();
	}
}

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
	debug_printf("Starting CPU ... ");
	if(!cpu_init()){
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
	process_t * p = process_create();
	if(p == NULL){
		debug_printf("couldn't make a process\n");
		return 1;
	}
	for(int i = 0; i < 10; i++){
		thread_t * t = thread_create(p, thread, 0);
		if(t == NULL){
			debug_printf("couldn't make thread %i\n", i);
			return 1;
		}
		add_thread(t, &runnable_queue);
	}
	switch_to_thread(pick_thread(&runnable_queue));
	return 1; // (it doesn't come back here)
}
