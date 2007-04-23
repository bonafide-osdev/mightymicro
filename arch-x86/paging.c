//              ---- paging.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

// There are LEVELS levels of tables: a level 1 one (a page table) says where pages
// are, and the others where the tables of the level below are. The top one has
// itself as one of its entries, so all of the running process's are at PAGE_TABLES.
#define ENTRIES (PAGE_SIZE / sizeof(pointer)) // how many each has
#define SPAN(level) ((pointer)PAGE_SIZE << (LEVEL_BITS * ((level) - 1))) // how much one entry's for
#define TOP_INDEX(virt) (((virt) & ADDRESS_MASK) / SPAN(LEVELS)) // which of the top one's is for this
#define KERNEL_TABLES TOP_INDEX(KERNEL_START) // the first of those that's the kernel's

// For all the page tables (every process's). What's in phys.c can be used while
// it's held, but not the other way around
static lock_t paging_lock;

// The entry for an address in the page table that it's in (so there has to be one)
static inline pointer *page_entry(pointer virt){
	return (pointer *)PAGE_TABLES + (virt & ADDRESS_MASK) / PAGE_SIZE;
}

// and in the level's table. (That's the entry for where the one below is)
static inline pointer *get_entry(pointer virt, unsigned level){
	pointer *entry = page_entry(virt);
	for(unsigned l = 1; l < level; l++){
		entry = page_entry((pointer)entry);
	}
	return entry;
}

// Is there a table of this level for an address ?
static bool has_table(pointer virt, unsigned level){
	for(unsigned l = LEVELS; l > level; l--){
		if(!(*get_entry(virt, l) & PRESENT)) return false;
	}
	return true;
}

// Make sure there is (mode: is it a program's ?). false: there's no memory. This is
// with paging_lock
static bool touch_table(pointer virt, unsigned level, pointer mode){
	for(unsigned l = LEVELS; l > level; l--){
		pointer *entry = get_entry(virt, l);
		if(!(*entry & PRESENT)){
			pointer table = mm_phys_alloc();
			if(table == 0) return false;
			*entry = table | (mode & USER_MODE) | WRITABLE | PRESENT;
			memset((void *)((pointer)get_entry(virt, l - 1) & PAGE_MASK), 0, PAGE_SIZE); // (nothing's in it)
		}
	}
	return true;
}

// Every process has the kernel's part of the top table, so nothing can be added to
// that later. (initldr made some of it)
bool __attribute__((section("init"))) paging_init(void){
	lock_init(&paging_lock);
	for(pointer virt = KERNEL_TABLES_START; virt < KERNEL_TABLES_STOP; virt += SPAN(LEVELS)){
		if(!touch_table(virt, LEVELS - 1, 0)){
			return false;
		}
	}
	return touch_table(WINDOW, 1, 0);
}

// Free what a level's table has for virt on (all of its entries, or the programs' part of
// the top one), and the tables below it. writable: only the pages that are.
// Returns how many pages that was
static size_t free_entries(pointer virt, unsigned level, bool writable){
	size_t pages = 0;
	size_t entries = (level == LEVELS) ? KERNEL_TABLES : ENTRIES;
	for(size_t i = 0; i < entries; i++, virt += SPAN(level)){
		pointer *entry = get_entry(virt, level);
		pointer page = *entry;
		if(!(page & PRESENT)) continue;
		if(level > 1){
			pages += free_entries(virt, level - 1, writable);
		}else if(writable && !(page & WRITABLE)){
			continue;
		}
		*entry = 0;
		mm_phys_free(page & PAGE_MASK);
		pages++;
	}
	return pages;
}

// initldr mapped them where they are, below the kernel. (The rest of what's there
// is its own code, which isn't writable: the other processors come from there)
size_t paging_free_info(void){
	size_t pages = free_entries(0, LEVELS, true);
	write_cr3(read_cr3()); // (none of it's mapped now)
	return pages;
}

bool paging_map(pointer virt, pointer phys, pointer mode){
	assert(virt % PAGE_SIZE == 0 && phys % PAGE_SIZE == 0);
	if(!(mode & PRESENT)){
		debug_printf("mapping %lx <= %lx without setting PRESENT bit!!!!!\n",virt,phys);
	}
	mm_phys_reference(phys);
	lock_grab(&paging_lock);
	if(!touch_table(virt, 1, mode)){
		lock_release(&paging_lock);
		mm_phys_free(phys);
		return false;
	}
	pointer *entry = page_entry(virt);
	pointer old = *entry;
	*entry = phys | mode; // map in the new page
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
static pointer read_entry(pointer virt){
	pointer entry = 0;
	lock_grab(&paging_lock);
	if(has_table(virt, 1)){
		entry = *page_entry(virt);
	}
	lock_release(&paging_lock);
	return entry;
}

pointer paging_phys_addr(pointer virt){
	pointer entry = read_entry(virt);
	return (entry & PRESENT) ? entry & PAGE_MASK : 0;
}

void paging_set_flags(pointer virt, u16 mode){
	lock_grab(&paging_lock);
	if(has_table(virt, 1)){ // is there even a page table ?
		pointer *entry = page_entry(virt);
		*entry = (*entry & PAGE_MASK) | mode;
		resetpg(virt); // update the cache
		flush_others(virt);
	}
	lock_release(&paging_lock);
}

void paging_unmap(pointer virt){
	pointer old = 0;
	lock_grab(&paging_lock);
	if(has_table(virt, 1)){ // is there even a page table ?
		pointer *entry = page_entry(virt);
		old = *entry & PAGE_MASK;
		*entry = 0; // (its gone)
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
	size_t i;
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
	const pointer *ours = get_entry(0, LEVELS);
	for(; i < ENTRIES; i++){
		page_directory_v[i] = ours[i];
	}
	page_directory_v[TOP_INDEX(PAGE_TABLES)] = page_directory | WRITABLE | PRESENT; // self-referenced (so we can edit all the page tables)
	mm_free((pointer)page_directory_v);
	return page_directory;
}

bool paging_map_range(pointer vaddress, pointer paddress , size_t size){
	pointer i;
	if(vaddress % PAGE_SIZE || paddress % PAGE_SIZE){
		return false;
	}
	for(i = vaddress; i < (vaddress + size); i += PAGE_SIZE){
		if(!paging_map(i , paddress + (i - vaddress), USER_MODE | WRITABLE | PRESENT)){
			return false;
		}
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
		bool mapped = paging_map(i, page, USER_MODE | WRITABLE | PRESENT);
		mm_phys_free(page); // (the mapping keeps it now)
		if(!mapped){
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

// Fill in a new page: with 0s, or a copy of another one. (It doesn't tell the other
// processors about WINDOW: each of them flushes it before it uses it)
static void fill_page(pointer page, const void *from){
	pointer *entry = page_entry(WINDOW);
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
		mm_phys_is_info(addr));
	if(!user && !kernel){
		return false;
	}
	addr &= PAGE_MASK;
	pointer needs = PRESENT | ((error & PF_WRITE) ? WRITABLE : 0) | ((error & PF_USER) ? USER_MODE : 0);
	pointer entry = read_entry(addr);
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
	bool mapped = paging_map(addr, page, (user ? USER_MODE : 0) | WRITABLE | PRESENT);
	mm_phys_free(page); // (the mapping keeps it now)
	return mapped;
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
	lock_grab(&paging_lock);
	set_address_space(p);
	pointer *entry = get_entry(virt, 2);
	pointer old = has_table(virt, 2) ? *entry : 0;
	if((old & PRESENT) && empty){
		for(u32 i = 0; i < ENTRIES; i++){
			if(*page_entry(virt + i * PAGE_SIZE) & PRESENT){
				paging_unmap(virt + i * PAGE_SIZE);
			}
		}
	}
	if(table != 0){
		if(touch_table(virt, 2, USER_MODE)){
			mm_phys_reference(table);
			*entry = table | USER_MODE | WRITABLE | PRESENT;
		}else{
			debug_printf("no memory to share\n");
		}
	}else if(old != 0){
		*entry = 0;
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
	free_entries(0, LEVELS, false);
	write_cr3(was);
	flush_others(FLUSH_ALL); // (one could be mapping something in it, once this is unlocked)
	lock_release(&paging_lock);
}

void paging_free_dir(pointer page_directory){
	mm_phys_free(page_directory);
}

// How many pages a level's table has for virt on (as in free_entries)
static size_t count_pages(pointer virt, unsigned level){
	size_t pages = 0;
	size_t entries = (level == LEVELS) ? KERNEL_TABLES : ENTRIES;
	for(size_t i = 0; i < entries; i++, virt += SPAN(level)){
		if(*get_entry(virt, level) & PRESENT){
			pages += (level > 1) ? count_pages(virt, level - 1) : 1;
		}
	}
	return pages;
}

size_t paging_user_size(struct process_s *p){
	lock_grab(&paging_lock);
	pointer was = read_cr3();
	write_cr3(p->page_directory);
	size_t pages = count_pages(0, LEVELS);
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
		debug_printf("PF @ 0x%lx { 0x%lx in %p }\n", cr2, stack_pc(stack), (void *)(my_cpu ? running_thread() : NULL));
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
		page = read_entry(addr) & PAGE_MASK;
		mm_phys_reference(page);
	}
	lock_release(&paging_lock);
	return page;
}
