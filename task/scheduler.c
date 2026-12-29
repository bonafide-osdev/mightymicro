//              ---- scheduler.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

//
// Uniprocessor scheduling is easy - we can have a single queue of runnable
// threads and pick the highest-priority thread out of that. Multiprocessor
// scheduling is harder.
//
// If we have a single runnable queue on an SMP machine, threads will always
// be moving from one processor to another. This won't do the cache hit rate
// any good: caches are local to each processor, so if we move a thread from
// its original processor we'll get a load of cache misses.
//
// Instead, we have one runnable queue for each processor. So threads are
// assigned to a processor: to begin with, the one that made them. A processor
// that has no others to run takes one from another processor's queue, which
// balances the load.
//

queue_t finished_queue = {0};

// Paused threads that would be running otherwise. (One that's waiting for something
// stays on that queue, and only comes here once it has got it)
static queue_t paused_queue = {0};

// (The queues are locked)
static void park(thread_t * thread)
{
	thread->parked = true;
	primitive_add_thread(thread, &paused_queue);
}

// The next thread from a queue that isn't paused, or NULL. (The queues are locked)
static thread_t * pick_unpaused(queue_t * queue)
{
	thread_t * thread;
	while ((thread = pick_thread(queue)) != NULL && thread->paused)
		park(thread);
	return thread;
}

// The next thread to run on this processor, or NULL. (The queues are locked)
static thread_t * pick_runnable(void)
{
	thread_t * thread = pick_unpaused(&my_cpu->runnable_queue);
	for (size_t i = 1; !thread && i < system.cpu_c; i++) {
		thread = pick_unpaused(&system.cpu[(my_cpu_id + i) % system.cpu_c]->runnable_queue);
		if (thread)
			thread->affinity = &my_cpu->runnable_queue; // (it's ours now)
	}
	return thread;
}

// Put the running thread on its queue. (The queues are locked, until there's been
// a switch to another one, so nothing else can run it yet)
static void queue_running(void)
{
	thread_t * me = running_thread();
	if (me != my_cpu->idle)
		primitive_add_thread(me, me->exit_queue);
	if (me->exit_queue == &finished_queue)
		collector_wake();
}

// (The queues are locked)
static void yield_locked(void)
{
	// This is before picking the next one, so if the running thread has the
	// highest priority, it carries on
	queue_running();
	thread_t * next = pick_runnable();
	if (!next) {
		// Out of threads to run.
		next = my_cpu->idle;
		if (!next) arch_no_threads();
	}
	if (next != running_thread())
		switch_to_thread(next);
	// (we've been picked again. It can be another processor now)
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
	if (thread->paused) {
		park(thread);
		yield_locked();
		return;
	}
	queue_running();
	switch_to_thread(thread);
	finish_context_switch();
}

void finish_context_switch(void)
{
	thread_t * me = running_thread();
	me->exit_queue = me->affinity;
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
	if (running_thread()->process->killed && queue != &finished_queue) {
		unlock_queues(); // (nothing would wake it)
		return;
	}
	wait_on_yield(queue);
	yield_locked();
}

// Is this processor waiting for something to run ? (The queues are locked)
static bool is_idle(const cpu_t * cpu)
{
	return cpu->idle != NULL && cpu->running == cpu->idle;
}

// A thread's ready to run. If that's on another processor's queue, wake that one if it's
// waiting, or else any that is (which takes it): they'd only look at the next tick. If it's on
// ours, this one usually waits for something soon, and that's quicker than moving it.
// (The queues are locked)
static void wake_for(const thread_t * thread)
{
	size_t waiting = system.cpu_c;
	if (thread->affinity == &my_cpu->runnable_queue)
		return;
	for (size_t i = 0; i < system.cpu_c; i++) {
		if (!is_idle(system.cpu[i]))
			continue;
		waiting = i;
		if (thread->affinity == &system.cpu[i]->runnable_queue)
			break;
	}
	if (waiting < system.cpu_c)
		arch_wake_cpu(waiting);
}

void reschedule_thread(thread_t * thread)
{
	reschedule_thread_with_priority(thread, thread->process->priority);
}

void reschedule_thread_with_priority(thread_t * thread, u32 priority)
{
	lock_queues();
	add_thread_with_priority(thread, thread->affinity, priority);
	wake_for(thread);
	unlock_queues();
}

void scheduler_pause(thread_t * thread)
{
	lock_queues();
	if (thread->process->killed) {
		unlock_queues();
		return;
	}
	thread->paused = true;
	if (thread == running_thread())
		yield_locked(); // (until it's resumed)
	else
		unlock_queues();
}

void scheduler_resume(thread_t * thread)
{
	lock_queues();
	thread->paused = false;
	if (thread->parked) {
		thread->parked = false;
		unqueue_thread(thread);
		reschedule_thread(thread);
	}
	unlock_queues();
}
