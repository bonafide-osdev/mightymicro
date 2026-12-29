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

	// The default value of exit_queue for this thread: the runnable_queue of the
	// processor that it runs on.
	queue_t * affinity;
		
	// Thread information
	bool empty;
	bool paused; // it isn't to be run (the queues' lock is for these)
	bool parked; // and it's on paused_queue
	struct process_s * process; // what process i belong to
	pointer stack; // its stack in the kernel
	pointer data; // whatever the program wants to know about this thread
	cap_id id; // its process's cap for it (0: it's one of the kernel's)

	// The number of times this thread has run
	int times_scheduled;

	// This thread's place in its process's list of threads.
	struct thread_s * next, * prev;

	arch_thread_t arch;
} thread_t;

// Memory that a driver has told a device about. The device can still write to it after the driver
// has crashed, so nothing else gets it until whoever has a cap for the process lets go of that: by
// then they've stopped the device
typedef struct device_memory_s {
	struct device_memory_s *next;
	pointer address; // where the process has it
	pointer start; // and where it really is
	size_t size;
} device_memory;

// What a process can be allowed to do. (The loader can do all of it, and gives the drivers what they need)
enum process_rights {
	right_hardware = 1, // use physical memory, I/O ports and IRQs
	right_modules = 2, // read what the boot loader loaded
	right_machines = 4, // connect this machine to others (only NPM can)
	right_all = 7
};

typedef struct process_s {
	atomic_t users; // its threads, and the caps for it: it ends when there are none
	atomic_t refs; // what's looking at this: it's freed when there are none
	bool dead; // its last thread is gone, so it can't get more threads or caps
	bool ended; // and everything it had is freed: whoever has a cap for it can be told
	u32 ended_order; // when that was (see next_order)
	volatile bool killed; // its threads end instead of going back to the program, and don't wait (see process_kill)
	struct process_s * next_unused; // (for the collector)

	enum proc_priority priority; // my priority
	u32 rights; // what I can do (process_rights): it's the same from when I have a thread
	mem_region *address_space; // my address space
	thread_t *thread; // my threads
	pointer vmc_page; // page which contains the virtual memory usage map
	u32 shared[64]; // which page tables it shares with other processes (a bit for each)
	lock_t vmc_lock;
	cap_table_t *caps;
	struct device_memory_s *device_memory; // what it has asked for with phys_grab_range (vmc_lock is for this)

	// Its threads that are waiting to receive something, and how many times they've
	// been told to look (the queues' lock is for these).
	queue_t ipc_queue;
	volatile u32 ipc_wakes;

	// What it is, for debugging.
	#define PROCESS_DESCRIPTION_LENGTH 63
	char description[PROCESS_DESCRIPTION_LENGTH + 1];

	// The line that it's printing, until all of that's there. (print_lock is for these)
	#define PROCESS_LINE_LENGTH 128
	char line[PROCESS_LINE_LENGTH];
	size_t line_length;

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

// Stop a thread from being run, or let it run again. (One that's running on another
// processor stops at that processor's next tick)
__C void scheduler_pause(thread_t * thread);
__C void scheduler_resume(thread_t * thread);

// Do the stuff that a thread should do as soon as it gets control
// (unlocking the queues, for example). Meant for use in yield(),
// mainly.
__C void finish_context_switch(void);

// The kernel's own threads run under this process.
extern process_t * kernel_process;

// The description is for debugging (it can be NULL).
// The caller's using it, until it calls process_unuse.
__C process_t *process_create(const char *description);
__C void process_print(process_t *p, char c); // once there's all of a line

// Something new uses a process (that something is using already), or doesn't any
// more. The collector ends one that nothing uses.
__C void process_use(process_t *p);
__C void process_unuse(process_t *p);
// Keep a process_t while it's looked at, even if the process ends. The caller has to
// know that it hasn't yet: something's using it, or one of its caps is still there (and
// it's locked, or what it's for is).
__C void process_grab(process_t *p);
__C void process_release(process_t *p);
__C void set_description(process_t *p, const char *description);

// stack is the thread's when it's in the kernel. user_stack is what a program's esp
// starts as (it can be 0, and it gets one itself)
__C thread_t *kernel_thread_create(process_t *p, void (*start)(thread_t *), pointer stack, size_t size);
__C thread_t *user_thread_create(process_t *p, pointer start, pointer stack, size_t size, pointer user_stack);
// Start a thread of a program. Returns its cap, which is p's (0: it can't)
__C cap_id program_thread_create(process_t *p, pointer start, pointer stack);

// Start the thread that destroys finished threads and unused processes. The rest is
// for it: threads that finish wake it, as do processes with no users or no refs.
__C bool collector_init(void);
__C void collector_wake(void); // (with the queues locked)
__C void collector_add_process(process_t *p);
// Destroy a thread that isn't running, or in a queue. The last one's process ends:
// its caps are closed and its memory's freed
__C void thread_destroy(thread_t *t);
__C void process_end(process_t *p);
// Keep these pages (each has a reference, for this) until the process is destroyed, or it frees all of them
// at once. false: there's no memory to remember them with
__C bool process_keep(process_t *p, pointer address, pointer start, size_t size);
__C void process_unkeep(process_t *p, pointer address, size_t size); // (with vmc_lock) it has freed this
__C void process_destroy(process_t *p); // (nothing can be using it)
// End all of a program's threads. Each one ends itself, once it's finished whatever it's doing in
// the kernel. (One that's running on another processor does at that one's next tick)
__C void process_kill(process_t *p);

// Is there a program that starts the others ? Start it (false: it can't)
__C bool have_loader(void);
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

// The threads that are asleep. Their priorities are when they wake up.
extern queue_t sleep_queue;

// Stop if a queue isn't valid. (With the queues locked.)
__C void check_queue(queue_t * queue);

// Print what's in a queue (and check it).
__C void print_queue(queue_t * queue);

// Print a thread, and what it's part of.
__C void print_thread(thread_t * thread);
__C void print_process(process_t * process);

// Print all of the processes, and how much memory they have.
__C void print_processes(void);

// Where a thread is, for debugging: a program's is where it left the program.
// (An address in the program, or in the kernel if it's the kernel's.)
__C pointer arch_thread_pc(thread_t * thread);
__C pointer arch_thread_sp(thread_t * thread);

#include "task/scheduler.h"
