//              ---- bfos-arch-linux.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#define PAGE_SIZE 4096
#define PAGE_MASK 0xFFFFF000
#define WRITABLE 1
#define PRESENT 2

// Enough for the C library
#define STACK_SIZE 0x10000

#include <ucontext.h>

typedef struct arch_system_s {

} arch_system_t;

typedef struct arch_thread_s {
	ucontext_t context; // where it is, when it isn't running
} arch_thread_t;


__C bool arch_system_init(void);

// Start using the first processor
__C bool cpu_init(void);

__C bool arch_task_init(void);

// When everything's started: find the boot modules, and free what was only
// needed for starting
__C bool arch_cleanup(void);

// Make vaddr the page that's at paddr
__C bool paging_map(pointer vaddr, pointer paddr, pointer flags);

__C void paging_unmap(pointer addr);

__C pointer paging_phys_addr(pointer vaddr);

// Make a new address space, for a process: 0 if there's no memory
__C pointer paging_create_dir(void);

struct process_s;
struct thread_s;
__C bool arch_kernel_thread_create(struct thread_s * thread, pointer start, pointer stack, size_t size, pointer user_stack);
__C bool arch_user_thread_create(struct thread_s * thread, pointer start, pointer stack, size_t size, pointer user_stack);

__C void set_address_space(struct process_s * process);

__C void switch_to_thread(struct thread_s * thread);

// (there's one of each, but the tests have more threads)
extern __thread struct cpu_s *my_cpu;
extern __thread unsigned int my_cpu_id;

static inline void arch_tick(void){}

// (there's one processor, and it's running)
static inline bool arch_start_cpus(void){ return true; }

// There's nothing left to run
__C void arch_no_threads(void) __attribute__((noreturn));
