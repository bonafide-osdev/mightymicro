//              ---- sleep.c ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

static queue_t sleep_queue = {0};

void sleep_thread(thread_t * thread, time_t time)
{
	thread->entry.priority.scalar = (u64)time;
	primitive_add_thread(thread, &sleep_queue);
}

void sched_tick(void){ // one tick goes by
	// Wake up any sleeping threads which need waking up.
	
	// We take things off the queue until we reach one which
	// shouldn't be woken up yet.
	thread_t * thread;
	while ((thread = pick_thread(&sleep_queue)) &&
		thread->entry.priority.scalar <= (u64)get_time())
			add_thread(thread, &runnable_queue);
			
	if (thread)
		// This one shouldn't be woken up yet.
		sleep_thread(thread, thread->entry.priority.scalar);
}
