//              ---- paging.c ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

pointer *kernel_pd;

bool __attribute__((section("init"))) paging_init(void){
	int i;
	pointer *page_table;

	// The page directory, and all of the kernel's page tables (the first 128
	// meg): every process has them, so they can't be added later
	kernel_pd = (pointer *)mm_phys_alloc_pre();
	if(kernel_pd == NULL){
		return false;
	}
	memset(kernel_pd, 0, PAGE_SIZE); // (what's after that isn't present)
	for(i = 0; i < 32; i++){
		page_table = (pointer *)mm_phys_alloc_pre();
		if(page_table == NULL){
			return false;
		}
		memset(page_table, 0, PAGE_SIZE);
		kernel_pd[i] = (pointer)page_table | WRITABLE | PRESENT;
	}
	// put the page directory as the last table, so we can edit all the page tables
	kernel_pd[1023] = (pointer)kernel_pd | WRITABLE | PRESENT;

	// Map 1 meg to 4 meg as they are (1:1): the kernel's code is there. Not the
	// first meg: a NULL pointer can't be used, and nothing writes to the
	// BIOS's memory
	page_table = (pointer *)(kernel_pd[0] & PAGE_MASK);
	for(i = 256; i < 1024; i++){
		page_table[i] = (i * PAGE_SIZE) | WRITABLE | PRESENT;
	}
	write_cr3((pointer)kernel_pd);
	init_paging_asm();
	return true;
}

// This gives a pointer to a page table entry
static inline pointer * page_address(u32 dir, u32 table) {
	return (pointer *)(0xFFC00000 + PAGE_SIZE * dir + 4 * table);
}

static inline pointer * page_table_address(u32 dir){
	return (pointer *)(0xFFFFF000 + (4 * dir));
}

// Make sure there's a page table there (mode: is it a program's ?)
static void touch_page_table(u32 idx_dir, u16 mode)
{
	if(!(*(page_table_address(idx_dir)) & PRESENT)){
		*(page_table_address(idx_dir)) = mm_phys_alloc() | (mode & USER_MODE) | WRITABLE | PRESENT;
		memset((void *)page_address(idx_dir,0),0,PAGE_SIZE); // (nothing's in it)
	}
}

bool paging_map(pointer virt, pointer phys, pointer mode){
	assert(virt % PAGE_SIZE == 0 && phys % PAGE_SIZE == 0);

	u32 idx_dir = virt / 0x400000; // which table to use
	u32 idx_table = (virt % 0x400000) / PAGE_SIZE; // which entry to use
	if(!(mode & PRESENT)){
		debug_printf("mapping %x <= %x without setting PRESENT bit!!!!!\n",virt,phys);
	}
	touch_page_table(idx_dir, mode);
	pointer old = *(page_address(idx_dir,idx_table));
	*(page_address(idx_dir,idx_table)) = phys | mode; // map in the new page
	resetpg(virt); // update the cache (probably should tell other processors about this too ....)
	// (after it's mapped: mm_phys_init maps the reference counts with this)
	mm_phys_reference(phys);
	if(old & PRESENT){ // was a page already mapped in
		mm_phys_free(old & PAGE_MASK); // deals with all the ref counting
	}
	return true;
}

pointer paging_phys_addr(pointer virt){
	u32 idx_dir = virt / 0x400000;
	u32 idx_table = (virt % 0x400000) / PAGE_SIZE;
	if((*(page_table_address(idx_dir)) & PRESENT) && (*(page_address(idx_dir,idx_table)) & PRESENT)){
		return *(page_address(idx_dir,idx_table)) & PAGE_MASK;
	}
	return 0;
}

void paging_change_flags(pointer virt, u16 mode){
	u32 idx_dir = virt / 0x400000;
	u32 idx_table = (virt % 0x400000) / PAGE_SIZE;
	if(*(page_table_address(idx_dir)) & PRESENT){ // is there even a page table ?
		*(page_address(idx_dir,idx_table)) = (*(page_address(idx_dir,idx_table)) & PAGE_MASK) | mode;
		resetpg(virt); // update the cache (probably should tell other processors about this too ....)
	}
}

void paging_unmap(pointer virt){
	u32 idx_dir = virt / 0x400000;
	u32 idx_table = (virt % 0x400000) / PAGE_SIZE;
	if(*(page_table_address(idx_dir)) & PRESENT){ // is there even a page table ?
		if(*(page_address(idx_dir,idx_table)) & PAGE_MASK){
			mm_phys_free(*(page_address(idx_dir,idx_table)) & PAGE_MASK);
		}
		*(page_address(idx_dir,idx_table)) = 0; // (its gone)
		resetpg(virt); // update the cache (probably should tell other processors about this too ....)
	}
}

bool paging_clone(pointer dest, pointer src)
{
	pointer phys = paging_phys_addr(src);
	if(phys == 0){
		return false;
	}
	pointer flags = *page_address(src / 0x400000, (src % 0x400000) / PAGE_SIZE);
	return paging_map(dest, phys, flags & (USER_MODE | WRITABLE | PRESENT));
}

pointer paging_create_pd(void){
	pointer page_directory = mm_phys_alloc();
	pointer *page_directory_v = (pointer *)mm_valloc(PAGE_SIZE); // somewhere to write to it
	int i;
	if(page_directory == 0 || page_directory_v == NULL){
		if(page_directory != 0) mm_phys_free(page_directory);
		if(page_directory_v != NULL) mm_free((pointer)page_directory_v);
		return 0;
	}
	paging_map((pointer)page_directory_v, page_directory, WRITABLE | PRESENT);

	// The kernel's part (the first 128 meg) is the same in all of them
	for(i = 0; i < 32; i++){
		page_directory_v[i] = *page_table_address(i);
	}
	// The rest is its own
	for(; i < 1023; i++){
		page_directory_v[i] = 0;
	}
	page_directory_v[1023] = page_directory | WRITABLE | PRESENT; // self-referenced (see paging_init)
	mm_free((pointer)page_directory_v);
	return page_directory;
}

bool paging_map_range(pointer vaddress, pointer paddress , size_t size){
	pointer i;
	if(vaddress % PAGE_SIZE || paddress % PAGE_SIZE){
		return false;
	}
	for(i = vaddress; i < (vaddress + size); i += PAGE_SIZE){
		paging_map(i , paddress + (i - vaddress), USER_MODE | WRITABLE | PRESENT);
	}
	return true;
}

bool paging_map_vrange(pointer vto, pointer vfrom, size_t size){
	pointer i;
	if(vto % PAGE_SIZE || vfrom % PAGE_SIZE){
		return false;
	}
	for(i = vto; i < (vto + size); i += PAGE_SIZE){
		(void)*(volatile char *)(vfrom + (i - vto)); // (page it in)
		if(!paging_clone(i, vfrom + (i - vto))){
			return false;
		}
	}
	return true;
}

// (processes don't have a page directory of their own yet)
void set_address_space(struct process_s * process){
	(void)process;
}

// Memory is only given a page when it's first used
void pagefault_handler(arch_stack_t *stack){
	pointer cr2 = read_cr2();
	pointer page = 0;
	bool by_kernel = !(stack->cs & 3);

	if(cr2 >= 0x400000 && cr2 < system.u_virt_stop && (by_kernel || cr2 >= system.u_virt_start)){
		page = mm_phys_alloc();
	}
	if(page == 0){ // a NULL pointer, or there's no memory left
		debug_printf("PF @ 0x%x { 0x%x in %p }\n", cr2, stack->eip, (void *)(my_cpu ? running_thread() : NULL));
		halt();
	}
	cr2 &= PAGE_MASK;
	if(cr2 < system.u_virt_start){
		paging_map(cr2, page, WRITABLE | PRESENT);
		// (reference counts start at 0, but the boot loader leaves
		// things in memory)
		memset((void *)cr2, 0, PAGE_SIZE);
	}else if(paging_phys_addr(cr2) != 0){
		// written to, but it isn't writable: make a copy that is
		pointer copy = mm_valloc(PAGE_SIZE);
		assert(copy != 0);
		paging_map(copy, page, WRITABLE | PRESENT);
		memcpy((void *)copy, (void *)cr2, PAGE_SIZE);
		paging_map(cr2, page, USER_MODE | WRITABLE | PRESENT);
		mm_free(copy);
	}else{
		vus_falloc(cr2, PAGE_SIZE);
		paging_map(cr2, page, USER_MODE | WRITABLE | PRESENT);
		memset((void *)cr2, 0, PAGE_SIZE);
	}
	mm_phys_free(page); // (the mapping keeps it now)
}
