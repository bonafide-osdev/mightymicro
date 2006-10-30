//              ---- paging.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

#define KERNEL_TABLES (KERNEL_START / 0x400000) // the kernel's first page table

// For all the page tables (every process's). What's in phys.c can be used while
// it's held, but not the other way around
static lock_t paging_lock;

// This gives a pointer to a page table entry
static inline pointer * page_address(u32 dir, u32 table) {
	return (pointer *)(PAGE_TABLES + PAGE_SIZE * dir + 4 * table);
}

static inline pointer * page_table_address(u32 dir){
	return (pointer *)(0xFFFFF000 + (4 * dir));
}

// Make sure there's a page table there (mode: is it a program's ?). This is with
// paging_lock
static void touch_page_table(u32 idx_dir, u16 mode)
{
	if(!(*(page_table_address(idx_dir)) & PRESENT)){
		pointer table = mm_phys_alloc();
		if(table == 0) return;
		*(page_table_address(idx_dir)) = table | (mode & USER_MODE) | WRITABLE | PRESENT;
		memset((void *)page_address(idx_dir,0),0,PAGE_SIZE); // (nothing's in it)
	}
}

static pointer phys_ref; // where the reference counts are (see phys.c)

// All of the kernel's page tables: every process has them, so they can't be
// added later. (initldr made some of them)
bool __attribute__((section("init"))) paging_init(void){
	lock_init(&paging_lock);
	phys_ref = mb_info->phys_ref;
	for(u32 i = KERNEL_TABLES; i < 1023; i++){
		touch_page_table(i, 0);
		if(!(*(page_table_address(i)) & PRESENT)){
			return false;
		}
	}
	return true;
}

// initldr mapped them where they are, below the kernel. (The rest of what's there
// is its own code, which isn't writable: the other processors are in it)
size_t paging_free_info(void){
	size_t pages = 0;
	for(u32 dir = 0; dir < KERNEL_TABLES; dir++){
		pointer table = *page_table_address(dir);
		if(!(table & PRESENT)) continue;
		for(u32 i = 0; i < 1024; i++){
			pointer page = *page_address(dir, i);
			if((page & PRESENT) && (page & WRITABLE)){
				mm_phys_free(page & PAGE_MASK);
				pages++;
			}
		}
		*page_table_address(dir) = 0;
		mm_phys_free(table & PAGE_MASK);
		pages++;
	}
	write_cr3(read_cr3()); // (none of it's mapped now)
	return pages;
}

bool paging_map(pointer virt, pointer phys, pointer mode){
	assert(virt % PAGE_SIZE == 0 && phys % PAGE_SIZE == 0);

	u32 idx_dir = virt / 0x400000; // which table to use
	u32 idx_table = (virt % 0x400000) / PAGE_SIZE; // which entry to use
	if(!(mode & PRESENT)){
		debug_printf("mapping %x <= %x without setting PRESENT bit!!!!!\n",virt,phys);
	}
	mm_phys_reference(phys);
	lock_grab(&paging_lock);
	touch_page_table(idx_dir, mode);
	pointer old = *(page_address(idx_dir,idx_table));
	*(page_address(idx_dir,idx_table)) = phys | mode; // map in the new page
	resetpg(virt); // update the cache (probably should tell other processors about this too ....)
	lock_release(&paging_lock);
	if(old & PRESENT){ // was a page already mapped in
		mm_phys_free(old & PAGE_MASK); // deals with all the ref counting
	}
	return true;
}

// What's in the page table for this address (0: there isn't one)
static pointer get_entry(pointer virt){
	pointer entry = 0;
	lock_grab(&paging_lock);
	if(*(page_table_address(virt / 0x400000)) & PRESENT){
		entry = *(page_address(virt / 0x400000, (virt % 0x400000) / PAGE_SIZE));
	}
	lock_release(&paging_lock);
	return entry;
}

pointer paging_phys_addr(pointer virt){
	pointer entry = get_entry(virt);
	return (entry & PRESENT) ? entry & PAGE_MASK : 0;
}

void paging_set_flags(pointer virt, u16 mode){
	u32 idx_dir = virt / 0x400000;
	u32 idx_table = (virt % 0x400000) / PAGE_SIZE;
	lock_grab(&paging_lock);
	if(*(page_table_address(idx_dir)) & PRESENT){ // is there even a page table ?
		*(page_address(idx_dir,idx_table)) = (*(page_address(idx_dir,idx_table)) & PAGE_MASK) | mode;
		resetpg(virt); // update the cache (probably should tell other processors about this too ....)
	}
	lock_release(&paging_lock);
}

void paging_unmap(pointer virt){
	u32 idx_dir = virt / 0x400000;
	u32 idx_table = (virt % 0x400000) / PAGE_SIZE;
	pointer old = 0;
	lock_grab(&paging_lock);
	if(*(page_table_address(idx_dir)) & PRESENT){ // is there even a page table ?
		old = *(page_address(idx_dir,idx_table)) & PAGE_MASK;
		*(page_address(idx_dir,idx_table)) = 0; // (its gone)
		resetpg(virt); // update the cache (probably should tell other processors about this too ....)
	}
	lock_release(&paging_lock);
	if(old != 0){ // (not until nothing can be using it)
		mm_phys_free(old);
	}
}

bool paging_clone(pointer dest, pointer src)
{
	pointer entry = get_entry(src);
	if(!(entry & PRESENT)){
		return false;
	}
	return paging_map(dest, entry & PAGE_MASK, entry & (USER_MODE | WRITABLE | PRESENT));
}

pointer paging_create_dir(void){
	pointer page_directory = mm_phys_alloc();
	pointer *page_directory_v = (pointer *)mm_valloc(PAGE_SIZE); // somewhere to write to it
	u32 i;
	if(page_directory == 0 || page_directory_v == NULL){
		if(page_directory != 0) mm_phys_free(page_directory);
		if(page_directory_v != NULL) mm_free((pointer)page_directory_v);
		return 0;
	}
	paging_map((pointer)page_directory_v, page_directory, WRITABLE | PRESENT);

	// Its own part
	for(i = 0; i < KERNEL_TABLES; i++){
		page_directory_v[i] = 0;
	}
	// The kernel's part is the same in all of them
	for(; i < 1023; i++){
		page_directory_v[i] = *page_table_address(i);
	}
	page_directory_v[1023] = page_directory | WRITABLE | PRESENT; // self-referenced (so we can edit all the page tables)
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

bool paging_copy_range(pointer vto, pointer vfrom, size_t size){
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

void set_address_space(struct process_s * process){
	if(process->page_directory != read_cr3()){
		write_cr3(process->page_directory);
	}
}

// Memory is only given a page when it's first used
void pagefault_handler(arch_stack_t *stack){
	pointer cr2 = read_cr2();
	pointer page = 0;
	bool by_kernel = !(stack->cs & 3);

	// (the kernel's are its heap, and what's known about physical memory)
	if((cr2 >= system.u_virt_start && cr2 < system.u_virt_stop) ||
	   (by_kernel && ((cr2 >= system.k_virt_start && cr2 < system.k_virt_stop) ||
	    (cr2 >= phys_ref && cr2 < PAGE_TABLES)))){
		page = mm_phys_alloc();
	}
	if(page == 0){ // a NULL pointer, or there's no memory left
		debug_printf("PF @ 0x%x { 0x%x in %p }\n", cr2, stack->eip, (void *)(my_cpu ? running_thread() : NULL));
		do_debug_printf(stack);
		halt();
	}
	cr2 &= PAGE_MASK;
	if(cr2 >= KERNEL_START){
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
