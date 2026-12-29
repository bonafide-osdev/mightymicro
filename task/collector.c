//              ---- collector.c ----
// this source code (making up part of the MM kernel)
// is copyright 2007 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

// A thread can't free its own stack, and a process can become unused anywhere (with
// all sorts locked), so a thread of the kernel's destroys them.

// (the queues' lock is for these)
static queue_t collector_queue = {0}; // it waits here when there's nothing to do
static process_t *unused;

void collector_wake(void){
	thread_t *t = pick_thread(&collector_queue);
	if(t != NULL){
		reschedule_thread(t);
	}
}

void collector_add_process(process_t *p){
	lock_queues();
	p->next_unused = unused;
	unused = p;
	collector_wake();
	unlock_queues();
}

static void collector(thread_t *me){
	(void)me;
	while(true){
		lock_queues();
		thread_t *t = pick_thread(&finished_queue);
		process_t *p = (t == NULL) ? unused : NULL;
		if(t == NULL && p == NULL){
			wait_on_locked(&collector_queue);
			continue;
		}
		if(p != NULL){
			unused = p->next_unused;
		}
		unlock_queues();
		if(t != NULL){
			thread_destroy(t);
		}else if(atomic_read(&p->refs) == 0){
			process_destroy(p);
		}else{ // nothing uses it
			if(!p->dead){ // (it never had a thread)
				process_end(p);
			}
			process_release(p);
		}
		yield();
	}
}

bool collector_init(void){
	pointer stack = mm_valloc(STACK_SIZE);
	thread_t *t = (stack == 0) ? NULL : kernel_thread_create(kernel_process, collector, stack, STACK_SIZE);
	if(t == NULL) return false;
	reschedule_thread(t);
	return true;
}
