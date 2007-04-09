//              ---- bfos-arch-x86.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#define PAGE_SIZE 4096
#define SHARE_SIZE 0x400000 // what one page table maps, which is what processes can share
#define PAGE_MASK (~(pointer)(PAGE_SIZE - 1))
#define PRESENT 1
#define WRITABLE 2
#define USER_MODE 4
#define ACCESSED 0x20
#define DIRTY 0x40

#define STACK_SIZE PAGE_SIZE

typedef struct arch_stack_s {
	// This is a little task stack. The things here are what get
	// pushed on by the interrupt handlers.

	// Don't change the order! It's pushed on like this by the code
	// in interrupts.s.

	// Stuff the handler pushes
	u32 gs;
	u32 fs;
	u32 es;
	u32 ds;
	u32 edi;
	u32 esi;
	u32 ebp;
	u32 orig_esp;
	u32 ebx;
	u32 edx;
	u32 ecx;
	u32 eax;
	u32 interrupt;

	// Stuff the processor pushes
	u32 error;
	u32 eip;
	u32 cs;
	u32 eflags;
	u32 esp;
	u32 ss;
} arch_stack_t;

typedef struct tss_s {
	u32 prev;
	u32 esp0;
	u32 ss0;
	u32 esp1;
	u32 ss1;
	u32 esp2;
	u32 ss2;
	u32 cr3;
	u32 eip;
	u32 eflags;
	u32 eax;
	u32 ecx;
	u32 edx;
	u32 ebx;
	u32 esp;
	u32 ebp;
	u32 esi;
	u32 edi;
	u32 es;
	u32 cs;
	u32 ss;
	u32 ds;
	u32 fs;
	u32 gs;
	u32 LDT;
	u16 trap;
	u16 IO_map;
} tss_t;

// Each processor's own variables are where its gs is. gcc's __thread would be
// simpler, but it only works out where they are once in a function: that's another
// processor's after a thread has been switched. (These read them each time)
typedef struct cpu_vars_s {
	struct cpu_s *cpu;
	u32 id;
} cpu_vars_t;

static inline struct cpu_s *arch_my_cpu(void){
	struct cpu_s *cpu;
	__asm__ volatile("movl %%gs:%c1, %0" : "=r"(cpu) : "i"(__builtin_offsetof(cpu_vars_t, cpu)));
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
	u32 saved_esp;
	u32 saved_eip;
	u32 ring0_esp; // the top of its stack in the kernel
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

__C pointer paging_phys_addr(pointer vaddr);

// (for system calls)
// The page that's at a user address (it's given one if it hasn't been used yet),
// with another reference to it: mm_phys_free it. If it's to be written to, it's one
// that isn't shared with who can't see that. 0 if there's no memory
__C pointer paging_grab(pointer vaddr, bool write);
__C bool mm_phys_free(pointer page);
// Get these pages, with a reference to each. false if something has one of them
__C bool mm_phys_grab_range(pointer start, size_t size);
// Map physical memory for the running process
__C bool paging_map_range(pointer vaddress, pointer paddress, size_t size);
// Map the pages at vfrom at vto too
__C bool paging_copy_range(pointer vto, pointer vfrom, size_t size);

// Make a new address space, for a process: 0 if there's no memory
__C pointer paging_create_dir(void);
// A page table that processes can share, with nothing in it (0: there's no room).
// Free it when no process uses it
__C pointer paging_new_table(void);
__C void paging_free_table(pointer table);
// Have a process use table for the SHARE_SIZE bytes at virt, in place of what it
// has (0: don't use one). empty: first unmap what's in the one it has
struct process_s;
__C void paging_set_table(struct process_s *p, pointer virt, pointer table, bool empty);

// How much of a process's memory has pages (what it shares counts too)
__C size_t paging_user_size(struct process_s *p);

// Free all of a process's memory (which nothing uses), and then its page directory
__C void paging_free_user(struct process_s *p);
__C void paging_free_dir(pointer page_directory);

struct process_s;
struct thread_s;
__C bool arch_kernel_thread_create(struct thread_s * thread, pointer start, pointer stack, size_t size, pointer user_stack);
__C bool arch_user_thread_create(struct thread_s * thread, pointer start, pointer stack, size_t size, pointer user_stack);

__C void set_address_space(struct process_s * process);

__C void switch_to_thread(struct thread_s * thread);

// There's been a tick: only one processor gets it, so tell the others
__C void arch_tick(void);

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
