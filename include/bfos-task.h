//              ---- bfos-task.h ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

typedef struct thread_s {
	// Thread information
	bool empty;
	bool paused;
	struct process * process; // what process i belong to

	// The number of times this thread has run
	int times_scheduled;

	time_t sleep_till;

	// The thread's place in whatever queue it's waiting on.
	struct thread * next;
	struct thread * prev;
		
	lock_t lock;

	arch_thread_t arch;
} thread_t;

enum proc_priority {
	finished_yesterday, finished_now, finished_soon, finished_later, finished_next_week, finished_next_year, finished_never
};

typedef struct process_s {
	enum proc_priority priority; // my priority
	size_t rtc; // how many threads do i have ?
	struct thread **thread; // my threads
	pointer vmc_page; // page which contains the virtual memory usage map
	bool kernel; // is it kernel-level(true) or user-level(false) 
	lock_t lock; // lock to prevent conflicting changes
	struct cap_table *caps;
} process_t;

__C bool task_init(void);
