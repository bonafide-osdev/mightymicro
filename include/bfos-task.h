//              ---- bfos-task.h ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

enum proc_priority {
	finished_yesterday, finished_now, finished_soon, finished_later, finished_next_week, finished_next_year, finished_never
};

union queue_priority {
	struct {
		// (the priority is in the top bits)
		unsigned long long id : 61;
		unsigned long long priority : 3; // enum proc_priority
	} fields;
	unsigned long long scalar;
};

typedef struct queue_entry_s {
	// See queue.c.
	struct queue_entry_s * left, * right;
	unsigned null_path_length;
	union queue_priority priority;
} queue_entry_t;

typedef struct {
	queue_entry_t * heap;
} queue_t;

typedef struct thread_s {
	// The thread's place in whatever queue it's waiting on.
	// This must be at the front of struct thread_s,
	// because we want to cast between thread_t and queue_entry_t.
	queue_entry_t entry;
		
	// Thread information
	bool empty;
	bool paused;
	struct process_s * process; // what process i belong to

	// The number of times this thread has run
	int times_scheduled;

	lock_t lock;

	arch_thread_t arch;
} thread_t;

typedef struct process_s {
	enum proc_priority priority; // my priority
	size_t rtc; // how many threads do i have ?
	thread_t **thread; // my threads
	pointer vmc_page; // page which contains the virtual memory usage map
	bool kernel; // is it kernel-level(true) or user-level(false) 
	lock_t lock; // lock to prevent conflicting changes
	struct cap_table *caps;
} process_t;

__C bool task_init(void);

__C bool queues_init(void);

// Remove the highest-priority thread from the queue "from" and return it.
// If "from" is empty, return 0.
__C thread_t * remove_thread(queue_t * from);

// Add a thread to another queue, giving it a custom queue_priority
// (mostly used by internal task things - add_thread_with priority is for
// giving a custom proc_priority).
// The thread must not be on a queue already.
__C void add_thread_with_priority_and_id(thread_t * thread, queue_t * to,
	union queue_priority priority);

//
// These functions are defined using the other ones:
//

// Add a thread to another queue, giving it a custom proc_priority.
__C void add_thread_with_priority(thread_t * thread, queue_t * to,
	enum proc_priority priority);

// Add a thread to another queue. The thread must not be on a queue already.
// The thread is added with its usual priority.
__C void add_thread(thread_t * thread, queue_t * to);

// Make a thread sleep until a certain time.
// The thread must not be on a queue already.
__C void sleep_thread(thread_t * thread, unsigned long long time);

__C void sched_tick(void);
