//              ---- bfos-arch-x86.h ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#define PAGE_SIZE 4096
#define PAGE_MASK 0xFFFFF000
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
	// in handlers.s.

	// save_state uses this space to call do_wait_kstack
	u32 ret_addr;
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

	// The end of the structure
	u32 end;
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
	bool fpuser; // has it used the fpu ?
	u32 fpu_data[128 + 3]; // a task_fpu_t, with room to align it (see fpu.c)
} arch_thread_t;

__C bool arch_system_init(void);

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
__C bool arch_kernel_thread_create(struct thread_s * thread, pointer start, pointer stack, size_t size);
__C bool arch_user_thread_create(struct thread_s * thread, pointer start, pointer stack, size_t size);

static inline time_t get_time(void){ return 0; }

__C void set_address_space(struct process_s * process);

__C void switch_to_thread(struct thread_s * thread);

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

static inline void debug_char(char c){
	outportb(0xe9,c);
}
