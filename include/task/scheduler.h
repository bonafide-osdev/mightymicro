//              ---- scheduler.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

// Scheduling, on top of queues. (See scheduler.c)

// Switch to another thread, and add the current thread
// to a queue (by default, its processor's runnable_queue -
// wait_on_yield will change that). It returns when the thread
// is scheduled again.
__C void yield(void);

// Like yield, but switch to a specific thread.
// The thread mustn't be on a queue already, and it mustn't be running.
__C void yield_to(thread_t * thread);

// Change the queue that the running thread will wait on
// when it yields. That's only for the next time.
__C void wait_on_yield(queue_t * queue);

// Change the thread's priority on its exit_queue temporarily.
__C void set_priority_on_yield(union queue_priority priority);

// Put the running thread to sleep on some queue.
// wait_on(queue) is equivalent to wait_on_yield(queue); yield().
__C void wait_on(queue_t * queue);

// The same, when the queues are locked already (once), which they aren't
// afterwards. Whatever was true when they were locked still is when the
// thread's on the queue, so nothing can try to wake it before that.
__C void wait_on_locked(queue_t * queue);

// Let a thread run (again). It mustn't be on any queue, and it mustn't be
// running.
__C void reschedule_thread(thread_t * thread);

// The same, but with another priority until it has run.
__C void reschedule_thread_with_priority(thread_t * thread, u32 priority);

// Print what's running, and what's waiting to run or sleeping.
__C void print_scheduling(void);
