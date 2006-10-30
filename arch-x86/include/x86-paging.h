//              ---- x86-paging.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#define KERNEL_START 0xF8000000 // what's from here on is the kernel's, in every process
#define PAGE_TABLES 0xFFC00000 // where all the page tables are (the page directory is the last one)

// asm goodies
// we have changed the mapping of a page
// so the cpu better update its knowledge of mapping
void resetpg(pointer addr);
// change to the specific cr3 (page directory)
void write_cr3(pointer cr3);

// the processor's control registers
static inline pointer read_cr0(void){
	pointer cr0;
	__asm__ volatile("mov %%cr0, %0" : "=r"(cr0));
	return cr0;
}
static inline void write_cr0(pointer cr0){
	__asm__ volatile("mov %0, %%cr0" : : "r"(cr0));
}
static inline pointer read_cr4(void){
	pointer cr4;
	__asm__ volatile("mov %%cr4, %0" : "=r"(cr4));
	return cr4;
}
static inline void write_cr4(pointer cr4){
	__asm__ volatile("mov %0, %%cr4" : : "r"(cr4));
}
static inline pointer read_cr2(void){
	pointer cr2;
	__asm__ volatile("mov %%cr2, %0" : "=r"(cr2));
	return cr2;
}
static inline pointer read_cr3(void){
	pointer cr3;
	__asm__ volatile("mov %%cr3, %0" : "=r"(cr3));
	return cr3;
}

// real C code (paging_map and so on are in bfos-arch-x86.h)
bool paging_init(void);
// free the pages that initldr told us things in (how many were there ?)
size_t paging_free_info(void);
// update the access to a given page
void paging_set_flags(pointer virt, u16 mode);
// map the same physical page at dest that's at src, with the same flags
bool paging_clone(pointer dest, pointer src);
// maps a length of physical memory to a length of virtual memory
// does it as USER_MODE | WRITABLE | PRESENT , possibly dangerous
bool paging_map_range(pointer vaddress, pointer paddress , size_t size);
// clone maps an entire linear range, rather than just a single page
bool paging_copy_range(pointer vto, pointer vfrom, size_t size);
// interrupt 14
void pagefault_handler(arch_stack_t *stack);
