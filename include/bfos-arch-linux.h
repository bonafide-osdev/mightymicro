//              ---- bfos-arch-linux.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#define PAGE_SIZE 4096
#define SHARE_SIZE (PAGE_SIZE * (PAGE_SIZE / sizeof(pointer))) // what one region of pages is for, which is what processes can share
#define PAGE_MASK (~(pointer)(PAGE_SIZE - 1))
// (like x86 and AMD64's page tables)
#ifdef __LP64__
#define LEVELS 4
#define LEVEL_BITS 9
#else
#define LEVELS 2
#define LEVEL_BITS 10
#endif
#define WRITABLE 1
#define PRESENT 2
#define CODE 4 // (only for regions' tables)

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
__C size_t paging_unmap_pages(pointer addr, size_t pages); // returns how many of them weren't mapped

__C pointer paging_phys_addr(pointer vaddr);

// "Physical" memory is the heap's
__C pointer mm_phys_alloc(void); // a page, with one reference (0: there's no room)
__C u32 mm_phys_reference(pointer page); // add another
__C bool mm_phys_free(pointer page); // remove one: was it the last ?
__C u32 mm_phys_refcount(pointer page);
__C u32 mm_phys_unused(void); // how many are free
// Pages are found when they're first used, so they're promised before that. false: there
// aren't that many. Whoever's promised one has to unpromise it when they get it, or won't
__C bool mm_phys_promise(size_t pages);
__C void mm_phys_unpromise(size_t pages);
__C size_t mm_phys_promised(void); // how many are
// The same for the kernel's heap (whose pages are unpromised when they're mapped)
__C bool paging_promise(size_t pages);
__C void paging_unpromise(size_t pages);

// What regions (see bfos-regions.h) are made with:
// A page of the kernel's, with 0s in it, and where that is. mm_free it (0: there's no memory)
__C pointer paging_new_page(pointer *phys);
// Fill in a page: with 0s, or a copy of another one
__C void paging_fill(pointer page, const pointer *from);
// Put the kernel's part in an address space's top table
__C void paging_add_kernel(pointer *table, pointer phys);
// What's at a program's address (or FLUSH_ALL) has changed: no processor remembers what
// it was, after this
#define FLUSH_ALL 0 // (nothing's ever there)
__C void paging_flush(pointer virt);
// (nothing uses these tables, but the tests look at them)
static inline pointer arch_region_table(pointer phys){
	return phys | PRESENT;
}
#define paging_combining 0
static inline pointer arch_region_page(pointer phys, bool writable, bool code){
	return phys | (writable ? WRITABLE : 0) | (code ? CODE : 0) | PRESENT;
}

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
static inline void arch_wake_cpu(size_t cpu){ (void)cpu; }

// (there's one processor, and it's running)
static inline bool arch_start_cpus(void){ return true; }

static inline void debug_char(char c){ putchar(c); }

// There's nothing left to run
__C void arch_no_threads(void) __attribute__((noreturn));
