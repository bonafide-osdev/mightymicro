//              ---- scheduler.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

queue_t runnable_queue = {0};
queue_t finished_queue = {0};

// Run another thread. (The queues are locked)
static void leave_to(thread_t * next)
{
	thread_t * me = running_thread();
	if (me != my_cpu->idle)
		primitive_add_thread(me, me->exit_queue);
	switch_to_thread(next);
	// (we've been picked again. It can be another processor now)
}

// (The queues are locked)
static void yield_locked(void)
{
	thread_t * me = running_thread();
	thread_t * next = pick_thread(&runnable_queue);
	if (!next && me->exit_queue != &runnable_queue) {
		// Out of threads to run.
		next = my_cpu->idle;
		if (!next) arch_no_threads();
	}
	if (next)
		leave_to(next);
	finish_context_switch();
}

void yield(void)
{
	lock_queues();
	yield_locked();
}

void yield_to(thread_t * thread)
{
	lock_queues();
	assert(thread != NULL && thread != running_thread());
	assert(thread->entry.queue == NULL && thread->entry.parent == NULL); // (it's on one)
	leave_to(thread);
	finish_context_switch();
}

void finish_context_switch(void)
{
	thread_t * me = running_thread();
	me->exit_queue = &runnable_queue;
	me->entry.priority = make_priority(me->process->priority);
	set_address_space(me->process);
	unlock_queues();
}

void wait_on_yield(queue_t * queue)
{
	running_thread()->exit_queue = queue;
}

void set_priority_on_yield(union queue_priority priority)
{
	running_thread()->entry.priority = priority;
}

void wait_on(queue_t * queue)
{
	lock_queues();
	wait_on_locked(queue);
}

void wait_on_locked(queue_t * queue)
{
	wait_on_yield(queue);
	yield_locked();
}
