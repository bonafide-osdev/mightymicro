//              ---- bfos-task.h ----
// this source code (making up part of the MM kernel)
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

	// The queue this thread should go in when it yields.
	queue_t * exit_queue;
		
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
	pointer page_directory; // where is my page directory ? (physical location)
	thread_t *thread; // my threads
	pointer vmc_page; // page which contains the virtual memory usage map
	u32 shared[32]; // which page tables it shares with other processes (a bit for each)
	lock_t vmc_lock;
	cap_table_t *caps;

	// Its threads that are waiting to receive something, and how many times they've
	// been told to look (the queues' lock is for these).
	queue_t ipc_queue;
	volatile u32 ipc_wakes;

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
	
// A priority that comes after all the ones there are for the same 32 bits.
__C union queue_priority make_priority(u32 priority);

// Add a thread to another queue. The thread must not be on a queue already.
// The thread is added with its usual priority.
__C void add_thread(thread_t * thread, queue_t * to);

// Sleep until a certain time.
__C void sleep_until(time_t time);

// Add a thread to another queue, using its thread->entry.priority as the
// priority.
// (can lead to starvation if not used carefully)
__C void primitive_add_thread(thread_t * thread, queue_t * to);

__C void sched_tick(void);

// Switch to another thread, and add the current thread
// to a queue (by default, the runnable_queue -
// wait_on_yield will change that). It returns when the thread
// is scheduled again.
__C void yield(void);

// Like yield, but switch to a specific thread.
// The thread mustn't be on a queue already.
__C void yield_to(thread_t * thread);

// Change the queue that the current thread will be put on
// when it yields.
__C void wait_on_yield(queue_t * queue);

// Change the thread's priority on its exit_queue temporarily.
__C void set_priority_on_yield(union queue_priority priority);

// wait_on(queue) is equivalent to wait_on_yield(queue); yield().
__C void wait_on(queue_t * queue);

// The same, when the queues are locked already (once), which they aren't
// afterwards. Whatever was true when they were locked still is when the
// thread's on the queue, so nothing can try to wake it before that.
__C void wait_on_locked(queue_t * queue);

// Do the stuff that a thread should do as soon as it gets control
// (unlocking the queues, for example). Meant for use in yield(),
// mainly.
__C void finish_context_switch(void);

extern queue_t runnable_queue;

__C process_t *process_create(void);

// stack is the thread's when it's in the kernel. user_stack is what a program's esp
// starts as (it can be 0, and it gets one itself)
__C thread_t *kernel_thread_create(process_t *p, void (*start)(thread_t *), pointer stack, size_t size);
__C thread_t *user_thread_create(process_t *p, pointer start, pointer stack, size_t size, pointer user_stack);

// Start the program that starts the others, if there is one (false: it can't)
__C bool start_loader(void);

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
