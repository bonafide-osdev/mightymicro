//              ---- sleep.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

queue_t sleep_queue = {0};

void sleep_until(time_t time)
{
	union queue_priority priority;
	priority.scalar = (u64)time; // (the first to wake up is the first in the queue)
	set_priority_on_yield(priority);
	wait_on(&sleep_queue);
}

void sched_tick(void){ // one tick goes by
	// Wake up any sleeping threads which need waking up.
	
	// We take things off the queue until we reach one which
	// shouldn't be woken up yet. (process_kill has to be able to find them all)
	thread_t * thread;
	lock_queues();
	while ((thread = pick_thread(&sleep_queue)) &&
		thread->entry.priority.scalar <= (u64)get_time())
			reschedule_thread(thread);
			
	if (thread)
		// This one shouldn't be woken up yet. (It keeps its priority, which is its time)
		primitive_add_thread(thread, &sleep_queue);
	unlock_queues();
}
