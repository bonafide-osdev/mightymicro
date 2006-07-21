//              ---- thread.c ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

thread_t *thread_create(process_t *p, void (*start)(thread_t *), pointer stack, size_t size){
	thread_t *t = (thread_t *)mm_malloc(sizeof(thread_t));
	if(t == NULL) return NULL;

	t->empty = false;
	t->paused = false;
	t->process = p;
	t->times_scheduled = 0; // not yet run
	t->entry.left = NULL;
	t->entry.right = NULL;
	t->entry.parent = NULL;
	t->entry.queue = NULL;
	t->entry.null_path_length = 1;

	if(!arch_thread_create(t, start, stack, size)){
		mm_free((pointer)t);
		return NULL;
	}

	lock_grab(&system.process_l);
	t->next = p->thread;
	t->prev = NULL;
	if(t->next) t->next->prev = t;
	p->thread = t;
	lock_release(&system.process_l);
	return t;
}

bool thread_pause(cap_id cap){
	debug_printf("NOT FINISHED, THREAD (0x%x) NOT ACTUALLY PAUSED\n", cap.id);
	return false;
}

bool thread_resume(cap_id cap){
	debug_printf("NOT FINISHED, THREAD (0x%x) NOT ACTUALLY RESUMED\n", cap.id);
	return false;
}

bool thread_sleep(pointer msec){
	debug_printf("(%u) NOT IMPLEMENTED\n", msec);
	return false;
}

void thread_delete_self(void){
	yield_to_queue(&finished_queue);
	arch_no_threads(); // (it only comes back if there's nothing else to run)
}

bool thread_delete(cap_id cap){
	debug_printf("NOT IMPLEMENTED (0x%x still exists)\n", cap.id);
	return false;
}
