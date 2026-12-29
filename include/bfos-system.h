//              ---- bfos-system.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

__C bool system_init(void);
__C void time_tick(u8 irq); // 1/100th of a second has gone by

typedef struct cpu_s {
	thread_t *running; // which thread is running ?
	thread_t *idle; // what it runs when there's nothing else (NULL: it stops)
	u32 id; // cpu's id
	u32 apic_id; // this processors id
	queue_t runnable_queue; // the threads that are ready to run on it
} cpu_t;

typedef struct mod_s {
	pointer start; // start of module (physical space)
	pointer end; // end of module (physical space)
	char *name; // name of module
} mod_t;

typedef struct system_s {
	process_t *process; // the entire process list
	lock_t process_l; // lock the process tree
	cpu_t **cpu; // system processes
	size_t cpu_c; // how many cpu's
	size_t mem_size; // how much memory do we have ?
	pointer k_virt_start; // where does the kernel's virtual memory start ?
	pointer k_virt_stop; // where does it end ?
	pointer u_virt_start; // where does the users virtual memory start ?
	pointer u_virt_stop; // where does it end ?
	time_t time; // in 1/100ths of a second (on x86, from the start of the year 0)
	mod_t *mods; // the boot modules
	size_t mod_c; // how many boot modules are there ?
	arch_system_t arch; // architecture specific stuff
} system_t;


extern system_t system;

// (it takes two reads, and another processor can change it between them)
static inline time_t get_time(void){
	volatile time_t *now = &system.time;
	time_t time;
	do {
		time = *now;
	} while(time != *now);
	return time;
}

// (my_cpu and my_cpu_id are the processor that this is running on: see bfos-arch-*.h)

#define running_thread() my_cpu->running
#define running_proc() my_cpu->running->process
