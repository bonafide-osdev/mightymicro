//              ---- tasks.c ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

static u32 kstack1[1024];
pointer * next_kstack = &kstack1[1023];

// (none of this is written yet)

bool arch_task_init(void){
	return false;
}

bool arch_thread_create(struct thread_s * thread, void (*start)(struct thread_s *), pointer stack, size_t size){
	(void)thread;
	(void)start;
	(void)stack;
	(void)size;
	return false;
}

void switch_to_thread(struct thread_s * thread){
	(void)thread;
}

void arch_no_threads(void){
	debug_printf("No threads left to run\n");
	halt();
}
