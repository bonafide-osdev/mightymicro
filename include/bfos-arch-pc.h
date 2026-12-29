//              ---- bfos-arch-pc.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

// The same for x86 and AMD64: each one's own header is before this

#define PAGE_SIZE 4096
#define PAGE_MASK (~(pointer)(PAGE_SIZE - 1))
#define SHARE_SIZE (PAGE_SIZE * (PAGE_SIZE / sizeof(pointer))) // what one page table maps, which is what processes can share
#define PRESENT 1
#define WRITABLE 2
#define USER_MODE 4
#define ACCESSED 0x20
#define DIRTY 0x40

#define STACK_SIZE PAGE_SIZE

// Each processor's own variables are where its gs is. gcc's __thread would be
// simpler, but it only works out where they are once in a function: that's another
// processor's after a thread has been switched. (These read them each time)
typedef struct cpu_vars_s {
	struct cpu_s *cpu;
	u32 id;
} cpu_vars_t;

static inline struct cpu_s *arch_my_cpu(void){
	struct cpu_s *cpu;
	__asm__ volatile("mov %%gs:%c1, %0" : "=r"(cpu) : "i"(__builtin_offsetof(cpu_vars_t, cpu)));
	return cpu;
}

static inline u32 arch_my_cpu_id(void){
	u32 id;
	__asm__ volatile("movl %%gs:%c1, %0" : "=r"(id) : "i"(__builtin_offsetof(cpu_vars_t, id)));
	return id;
}

#define my_cpu arch_my_cpu()
#define my_cpu_id arch_my_cpu_id()

typedef struct arch_system_s {
	pointer apic_addr;
	pointer ioapic_addr;
} arch_system_t;

struct thread_s;

typedef struct task_fpu_s {
	u32 data[128]; // all the data from the fpu && sse (512 bytes)
} task_fpu_t;

typedef struct arch_thread_s {
	// Where it is, when it isn't running
	pointer saved_sp;
	pointer saved_pc;
	pointer ring0_sp; // the top of its stack in the kernel
	bool program; // is it a program's ?
	bool fpuser; // has it used the fpu ?
	u32 fpu_data[128 + 3]; // a task_fpu_t, with room to align it (see fpu.c)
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

// Physical memory. (These are 0 or false if there's no room, or something else has it)
__C pointer mm_phys_alloc(void); // a page, with one reference
__C u32 mm_phys_reference(pointer page); // add another
__C bool mm_phys_free(pointer page); // remove one: was it the last ?
__C u32 mm_phys_refcount(pointer page);
__C u32 mm_phys_unused(void); // how many are free
__C size_t mm_phys_available(void); // and haven't been promised
// Pages are found when they're first used, so they're promised before that. false: there
// aren't that many. Whoever's promised one has to unpromise it when they get it, or won't
__C bool mm_phys_promise(size_t pages);
__C void mm_phys_unpromise(size_t pages);
__C size_t mm_phys_promised(void); // how many are
// The same for the kernel's heap (whose pages are unpromised when they're mapped)
__C bool paging_promise(size_t pages);
__C void paging_unpromise(size_t pages);
// Get these pages, with a reference to each
__C bool mm_phys_grab_range(pointer start, size_t size);
__C bool mm_phys_is_ram(pointer page); // (one that something has. The rest are devices')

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
// What the processor's tables have for a region's table, and for a page
static inline pointer arch_region_table(pointer phys){
	return phys | USER_MODE | WRITABLE | PRESENT;
}
extern pointer paging_combining; // the flag for MR_COMBINING (0: this processor can't do that)
extern pointer paging_not_code; // the flag for a page that can't be run (0: this processor doesn't have one)
static inline pointer arch_region_page(pointer phys, bool writable, bool code){
	return phys | USER_MODE | (writable ? WRITABLE : 0) | (code ? 0 : paging_not_code) | PRESENT;
}

struct process_s;
struct thread_s;
__C bool arch_kernel_thread_create(struct thread_s * thread, pointer start, pointer stack, size_t size, pointer user_stack);
__C bool arch_user_thread_create(struct thread_s * thread, pointer start, pointer stack, size_t size, pointer user_stack);

__C void set_address_space(struct process_s * process);

__C void switch_to_thread(struct thread_s * thread);

// There's been a tick: only one processor gets it, so tell the others
__C void arch_tick(void);

// Have another processor look for something better to run
__C void arch_wake_cpu(size_t cpu);

// Have all the processors run threads (when they have none, they wait for one)
__C bool arch_start_cpus(void);

// There's nothing left to run
__C void arch_no_threads(void) __attribute__((noreturn));

static inline void outportb(u16 port, u8 data) {
	__asm__ volatile("outb %%al, %%dx" : : "d"(port), "a"(data));
}

static inline void outportw(u16 port, u16 data) {
	__asm__ volatile("outw %%ax, %%dx" : : "d"(port), "a"(data));
}

static inline void outportl(u16 port, u32 data) {
	__asm__ volatile("outl %%eax, %%dx" : : "d"(port), "a"(data));
}

static inline u8 inportb(u16 port) {
	u8 result;
	__asm__ volatile("inb %%dx, %%al" : "=a"(result) : "d"(port));
	return result;
}

static inline u16 inportw(u16 port) {
	u16 result;
	__asm__ volatile("inw %%dx, %%ax" : "=a"(result) : "d"(port));
	return result;
}

static inline u32 inportl(u16 port) {
	u32 result;
	__asm__ volatile("inl %%dx, %%eax" : "=a"(result) : "d"(port));
	return result;
}

__C void debug_char(char c);
