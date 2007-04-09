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

// A page of the kernel's address space, for pagefault_handler to fill a new page in
// before it's mapped. (With paging_lock. Only what's below the heap isn't used)
#define WINDOW KERNEL_START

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
// is its own code, which isn't writable: the other processors come from there)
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
		debug_printf("mapping %lx <= %lx without setting PRESENT bit!!!!!\n",virt,phys);
	}
	mm_phys_reference(phys);
	lock_grab(&paging_lock);
	touch_page_table(idx_dir, mode);
	pointer old = *(page_address(idx_dir,idx_table));
	*(page_address(idx_dir,idx_table)) = phys | mode; // map in the new page
	resetpg(virt); // update the cache
	if(old & PRESENT){
		flush_others(virt);
	}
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
		resetpg(virt); // update the cache
		flush_others(virt);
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
		resetpg(virt); // update the cache
		if(old != 0){
			flush_others(virt);
		}
	}
	lock_release(&paging_lock);
	if(old != 0){ // (not until nothing can be using it)
		mm_phys_free(old);
	}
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
		pointer page = paging_grab(vfrom + (i - vto), true);
		if(page == 0){
			return false;
		}
		paging_map(i, page, USER_MODE | WRITABLE | PRESENT);
		mm_phys_free(page); // (the mapping keeps it now)
	}
	return true;
}

void set_address_space(struct process_s * process){
	if(process->page_directory != read_cr3()){
		write_cr3(process->page_directory);
	}
}

// Fill in a new page: with 0s, or a copy of another one. (It doesn't tell the other
// processors about WINDOW: each of them flushes it before it uses it)
static void fill_page(pointer page, const void *from){
	pointer *entry = page_address(WINDOW / 0x400000, (WINDOW % 0x400000) / PAGE_SIZE);
	*entry = page | WRITABLE | PRESENT;
	resetpg(WINDOW);
	if(from == NULL){
		memset((void *)WINDOW, 0, PAGE_SIZE);
	}else{
		memcpy((void *)WINDOW, from, PAGE_SIZE);
	}
	*entry = 0;
	resetpg(WINDOW);
}

#define PF_WRITE 2 // (these are in its error code)
#define PF_USER 4

// Give addr a page, or a copy that can be written to. false if it can't have one
static bool page_in(pointer addr, u32 error){
	bool user = (addr >= system.u_virt_start && addr < system.u_virt_stop);
	// (the kernel's are its heap, and what's known about physical memory)
	bool kernel = !(error & PF_USER) && ((addr >= system.k_virt_start && addr < system.k_virt_stop) ||
		(addr >= phys_ref && addr < PAGE_TABLES));
	if(!user && !kernel){
		return false;
	}
	addr &= PAGE_MASK;
	pointer needs = PRESENT | ((error & PF_WRITE) ? WRITABLE : 0) | ((error & PF_USER) ? USER_MODE : 0);
	pointer entry = get_entry(addr);
	if((entry & needs) == needs){
		resetpg(addr); // another processor has just done it
		return true;
	}
	if(kernel && (entry & PRESENT)){
		return false;
	}
	pointer page = mm_phys_alloc();
	if(page == 0){
		return false;
	}
	// (when it's there already, it's been written to but it isn't writable. It's
	// filled in before it's mapped, as then other processors can use it.
	// Reference counts start at 0, but the boot loader leaves things in memory)
	fill_page(page, (entry & PRESENT) ? (const void *)addr : NULL);
	paging_map(addr, page, (user ? USER_MODE : 0) | WRITABLE | PRESENT);
	mm_phys_free(page); // (the mapping keeps it now)
	return true;
}

pointer paging_new_table(void){
	pointer table = mm_phys_alloc();
	if(table != 0){
		lock_grab(&paging_lock);
		fill_page(table, NULL);
		lock_release(&paging_lock);
	}
	return table;
}

void paging_free_table(pointer table){
	mm_phys_free(table);
}

void paging_set_table(struct process_s *p, pointer virt, pointer table, bool empty){
	assert(virt % SHARE_SIZE == 0);
	u32 dir = virt / SHARE_SIZE;
	lock_grab(&paging_lock);
	set_address_space(p);
	pointer old = *page_table_address(dir);
	if((old & PRESENT) && empty){
		for(u32 i = 0; i < 1024; i++){
			if(*page_address(dir, i) & PRESENT){
				paging_unmap(virt + i * PAGE_SIZE);
			}
		}
	}
	if(table != 0){
		mm_phys_reference(table);
		*page_table_address(dir) = table | USER_MODE | WRITABLE | PRESENT;
	}else{
		*page_table_address(dir) = 0;
	}
	write_cr3(read_cr3()); // (the old table's mapped too)
	flush_others(FLUSH_ALL);
	set_address_space(running_proc());
	lock_release(&paging_lock);
	if(old & PRESENT){
		mm_phys_free(old & PAGE_MASK);
	}
}

void paging_free_user(struct process_s *p){
	lock_grab(&paging_lock);
	pointer was = read_cr3();
	write_cr3(p->page_directory);
	for(u32 dir = 0; dir < KERNEL_TABLES; dir++){
		pointer table = *page_table_address(dir);
		if(!(table & PRESENT)) continue;
		for(u32 i = 0; i < 1024; i++){
			pointer page = *page_address(dir, i);
			if(page & PRESENT) mm_phys_free(page & PAGE_MASK);
		}
		*page_table_address(dir) = 0;
		mm_phys_free(table & PAGE_MASK);
	}
	write_cr3(was);
	flush_others(FLUSH_ALL); // (one could be mapping something in it, once this is unlocked)
	lock_release(&paging_lock);
}

void paging_free_dir(pointer page_directory){
	mm_phys_free(page_directory);
}

size_t paging_user_size(struct process_s *p){
	size_t pages = 0;
	lock_grab(&paging_lock);
	pointer was = read_cr3();
	write_cr3(p->page_directory);
	for(u32 dir = 0; dir < KERNEL_TABLES; dir++){
		if(!(*page_table_address(dir) & PRESENT)) continue;
		for(u32 i = 0; i < 1024; i++){
			pages += (*page_address(dir, i) & PRESENT) != 0;
		}
	}
	write_cr3(was);
	lock_release(&paging_lock);
	return pages * PAGE_SIZE;
}

// Memory is only given a page when it's first used
void pagefault_handler(arch_stack_t *stack){
	pointer cr2 = read_cr2();
	// (it can happen with this lock already: phys.c uses what's here too)
	lock_grab(&paging_lock);
	bool done = page_in(cr2, stack->error);
	lock_release(&paging_lock);
	if(!done){ // a NULL pointer, or there's no memory left
		lock_grab(&print_lock);
		debug_printf("PF @ 0x%lx { 0x%x in %p }\n", cr2, stack->eip, (void *)(my_cpu ? running_thread() : NULL));
		do_debug_printf(stack);
		lock_release(&print_lock);
		print_scheduling(); // (its locks come before print_lock)
		print_processes();
		halt();
	}
	if(cr2 < KERNEL_START && running_thread() != NULL){
		vus_falloc(cr2 & PAGE_MASK, PAGE_SIZE); // (it might not have been allocated)
	}
}

pointer paging_grab(pointer addr, bool write){
	pointer page = 0;
	lock_grab(&paging_lock);
	if(page_in(addr, PF_USER | (write ? PF_WRITE : 0))){
		page = get_entry(addr) & PAGE_MASK;
		mm_phys_reference(page);
	}
	lock_release(&paging_lock);
	return page;
}
