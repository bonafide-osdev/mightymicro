//              ---- bfos-task.h ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

enum proc_priority {
	finished_yesterday, finished_now, finished_soon, finished_later, finished_next_week, finished_next_year, finished_never
};

union queue_priority {
	struct {
		// (the priority is the top half)
		u32 id;
		u32 priority;
	} fields;
	u64 scalar;
};

typedef struct queue_entry_s {
	// See queue.c.
	struct queue_entry_s * left, * right;
	
	// The parent of the node. NULL if it's the top node.
	struct queue_entry_s * parent;
	// The queue that the node belongs to, but only if this
	// is the top node (i.e. if parent is NULL). NULL otherwise.
	struct queue_s * queue;
	unsigned null_path_length;
	union queue_priority priority;
} queue_entry_t;

typedef struct queue_s {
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

	// This thread's place in its process's list of threads.
	struct thread_s * next, * prev;

	arch_thread_t arch;
} thread_t;

typedef struct process_s {
	enum proc_priority priority; // my priority
	thread_t *thread; // my threads
	pointer vmc_page; // page which contains the virtual memory usage map
	lock_t vmc_lock;
	cap_table_t *caps;

	// This process's place in the list of processes.
	struct process_s * next, * prev;
} process_t;

__C bool task_init(void);

__C bool queues_init(void);

// Remove the highest-priority thread from the queue "from" and return it.
// If "from" is empty, return 0.
__C thread_t * pick_thread(queue_t * from);

// Remove a thread from any queue it's on.
__C void unqueue_thread(thread_t * thread);

// Add a thread to another queue, with a custom priority.
// The thread must not be on a queue already.
__C void add_thread_with_priority(thread_t * thread, queue_t * to,
	u32 priority);
	
// Add a thread to another queue. The thread must not be on a queue already.
// The thread is added with its usual priority.
__C void add_thread(thread_t * thread, queue_t * to);

// Make a thread sleep until a certain time.
// The thread must not be on a queue already.
// This doesn't switch to another thread - if "thread" could be
// the running thread, use yield_to_queue(NULL) afterwards.
__C void sleep_thread(thread_t * thread, time_t time);

// Add a thread to another queue, using its thread->entry.priority as the
// priority.
// (can lead to starvation if not used carefully)
__C void primitive_add_thread(thread_t * thread, queue_t * to);

__C void sched_tick(void);

// Switch to another thread, and add the currently running
// thread to a queue. The function will block until the thread
// is scheduled again.
// If queue is NULL, the thread won't be added to a queue.
__C void yield_to_queue(queue_t * queue);
// Switch to another thread and make this thread runnable.
__C void yield(void);

extern queue_t runnable_queue;

__C process_t *process_create(void);

__C thread_t *thread_create(process_t *p, void (*start)(thread_t *), pointer stack, size_t size);

// (for syscalls)
__C bool thread_pause(cap_id cap);
__C bool thread_resume(cap_id cap);
__C bool thread_sleep(pointer msec);
__C void thread_delete_self(void);
__C bool thread_delete(cap_id cap);

// Lock and unlock the queues. They stay locked while threads are switched:
// the thread that starts to run unlocks them.
__C void lock_queues(void);
__C void unlock_queues(void);

// A queue of threads that are ready to be deleted.
extern queue_t finished_queue;
