//              ---- scheduler.c ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

queue_t runnable_queue = {0};

void yield_to_queue(queue_t * queue)
{
	thread_t * next = pick_thread(&runnable_queue);
	
	if (next) {
		if (queue) add_thread(running_thread(), queue);
		switch_to_thread(next);
		set_address_space(running_proc());
	}
}

void yield(void) { yield_to_queue(&runnable_queue); }
