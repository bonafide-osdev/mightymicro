//              ---- paging.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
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

// For the kernel's page tables, and WINDOW. (A program's are made by regions.) What's in phys.c can be used while
// it's held, but not the other way around
static lock_t paging_lock;

pointer paging_not_code;
pointer paging_combining;

#define WRITE_THROUGH 8 // (a page's flag, which is the second thing in MSR_PAT. Nothing else uses it)
#define PAT_SECOND 0xFF00
#define PAT_COMBINING 0x0100 // (what that is once it's been changed)

// (32-bit entries have no room for that flag: it'd need PAE)
void paging_init_cpu(void){
	if(cpuid_check_flag(16)){
		u32 low, high;
		__asm__ volatile("rdmsr" : "=a"(low), "=d"(high) : "c"(MSR_PAT));
		__asm__ volatile("wrmsr" : : "a"((low & ~PAT_SECOND) | PAT_COMBINING), "d"(high), "c"(MSR_PAT));
		paging_combining = WRITE_THROUGH;
	}
#ifdef ARCH_AMD64
	if(cpuid_check_extended_flag(20)){
		u32 low, high;
		__asm__ volatile("rdmsr" : "=a"(low), "=d"(high) : "c"(MSR_EFER));
		__asm__ volatile("wrmsr" : : "a"(low | EFER_NXE), "d"(high), "c"(MSR_EFER));
		paging_not_code = (pointer)1 << 63;
	}
#endif
}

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

// Make sure there is. false: there's no memory. This is with paging_lock
static bool touch_table(pointer virt, unsigned level){
	for(unsigned l = LEVELS; l > level; l--){
		pointer *entry = get_entry(virt, l);
		if(!(*entry & PRESENT)){
			pointer table = mm_phys_alloc();
			if(table == 0) return false;
			*entry = table | WRITABLE | PRESENT;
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
		if(!touch_table(virt, LEVELS - 1)){
			return false;
		}
	}
	return touch_table(WINDOW, 1);
}

// Free the writable pages that a level's table has for virt on (all of its entries, or the
// programs' part of the top one), and the tables below it. Returns how many that was
static size_t free_entries(pointer virt, unsigned level){
	size_t pages = 0;
	size_t entries = (level == LEVELS) ? KERNEL_TABLES : ENTRIES;
	for(size_t i = 0; i < entries; i++, virt += SPAN(level)){
		pointer *entry = get_entry(virt, level);
		pointer page = *entry;
		if(!(page & PRESENT)) continue;
		if(level > 1){
			pages += free_entries(virt, level - 1);
		}else if(!(page & WRITABLE)){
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
	size_t pages = free_entries(0, LEVELS);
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
	if(!touch_table(virt, 1)){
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
	if(!(old & PRESENT) && mm_is_heap(virt)){
		mm_phys_unpromise(1); // (this is what mm_valloc was promised)
	}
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

#define FLUSH_PAGES 32 // how many are unmapped before the other processors are told

// (Telling them can take a long time, as each one has to answer. So it isn't for every page)
size_t paging_unmap_pages(pointer virt, size_t pages){
	size_t unused = 0;
	while(pages > 0){
		pointer old[FLUSH_PAGES], last = 0;
		size_t count = 0;
		lock_grab(&paging_lock);
		for(; pages > 0 && count < FLUSH_PAGES; pages--, virt += PAGE_SIZE){
			pointer *entry = has_table(virt, 1) ? page_entry(virt) : NULL;
			if(entry == NULL || !(*entry & PRESENT)){
				unused++;
				continue;
			}
			old[count++] = *entry & PAGE_MASK;
			*entry = 0;
			resetpg(virt);
			last = virt;
		}
		if(count > 0){
			flush_others((count == 1) ? last : FLUSH_ALL);
		}
		lock_release(&paging_lock);
		for(size_t i = 0; i < count; i++){ // (not until nothing can be using them)
			mm_phys_free(old[i]);
		}
	}
	return unused;
}

void paging_add_kernel(pointer *table, pointer phys){
	// (it's the same in all of them)
	const pointer *ours = get_entry(0, LEVELS);
	for(size_t i = KERNEL_TABLES; i < ENTRIES; i++){
		table[i] = ours[i];
	}
	table[TOP_INDEX(PAGE_TABLES)] = phys | WRITABLE | PRESENT; // self-referenced (so we can edit all the page tables)
}

bool paging_promise(size_t pages){
	return mm_phys_promise(pages);
}

void paging_unpromise(size_t pages){
	mm_phys_unpromise(pages);
}

pointer paging_new_page(pointer *phys){
	pointer address = mm_valloc(PAGE_SIZE);
	pointer page = (address == 0) ? 0 : mm_phys_alloc();
	if(page != 0){
		paging_fill(page, NULL);
		bool mapped = paging_map(address, page, WRITABLE | PRESENT);
		mm_phys_free(page); // (the mapping keeps it now)
		if(mapped){
			*phys = page;
			return address;
		}
	}
	if(address != 0) mm_free(address);
	return 0;
}

void paging_flush(pointer virt){
	lock_grab(&paging_lock); // (flush_others needs it)
	if(virt == FLUSH_ALL){
		write_cr3(read_cr3());
	}else{
		resetpg(virt);
	}
	flush_others(virt);
	lock_release(&paging_lock);
}

void set_address_space(struct process_s * process){
	if(process->address_space->phys != read_cr3()){
		write_cr3(process->address_space->phys);
	}
}

// Map a page for the kernel to use for a moment, at one of the pages from WINDOW on. (It
// doesn't tell the other processors: each of them flushes these before it uses them)
static void *look_at(unsigned n, pointer page){
	pointer virt = WINDOW + n * PAGE_SIZE;
	*page_entry(virt) = page | WRITABLE | PRESENT;
	resetpg(virt);
	return (void *)virt;
}

void paging_fill(pointer page, const pointer *from){
	lock_grab(&paging_lock);
	void *to = look_at(0, page);
	if(from == NULL){
		memset(to, 0, PAGE_SIZE);
	}else{
		memcpy(to, look_at(1, *from), PAGE_SIZE);
	}
	for(unsigned n = 0; n < 2; n++){
		*page_entry(WINDOW + n * PAGE_SIZE) = 0;
		resetpg(WINDOW + n * PAGE_SIZE);
	}
	lock_release(&paging_lock);
}

#define PF_WRITE 2 // (these are in its error code)
#define PF_USER 4
#define PF_PRESENT 1 // there's a page, but it can't be used like that
#define PF_CODE 16 // it was to run what's there

// Give one of the kernel's addresses a page. false if it can't have one
static bool page_in(pointer addr, u32 error){
	// (its heap, and what's known about physical memory)
	if((error & PF_USER) || !((addr >= system.k_virt_start && addr < system.k_virt_stop) || mm_phys_is_info(addr))){
		return false;
	}
	addr &= PAGE_MASK;
	pointer needs = PRESENT | ((error & PF_WRITE) ? WRITABLE : 0);
	pointer entry = read_entry(addr);
	if((entry & needs) == needs){
		resetpg(addr); // another processor has just done it
		return true;
	}
	if(entry & PRESENT){
		return false;
	}
	pointer page = mm_phys_alloc();
	if(page == 0){
		return false;
	}
	// (Reference counts start at 0, but the boot loader leaves things in memory)
	paging_fill(page, NULL);
	bool mapped = paging_map(addr, page, WRITABLE | PRESENT);
	mm_phys_free(page); // (the mapping keeps it now)
	return mapped;
}

// Memory is only given a page when it's first used
void pagefault_handler(arch_stack_t *stack){
	pointer cr2 = read_cr2();
	bool done;
	if(cr2 >= system.u_virt_start && cr2 < system.u_virt_stop){
		// (nothing makes a page that's there into code)
		done = running_thread() != NULL && (stack->error & (PF_PRESENT | PF_CODE)) != (PF_PRESENT | PF_CODE) &&
		       vus_fault(running_proc(), cr2, stack->error & PF_WRITE);
	}else{
		// (it can happen with this lock already: phys.c uses what's here too)
		lock_grab(&paging_lock);
		done = page_in(cr2, stack->error);
		lock_release(&paging_lock);
	}
	if(!done){ // a NULL pointer, or there's no memory left
		lock_grab(&print_lock);
		debug_printf("PF @ 0x%lx { 0x%lx in %p }\n", cr2, stack_pc(stack), (void *)(my_cpu ? running_thread() : NULL));
		do_debug_printf(stack);
		lock_release(&print_lock);
		program_fault(stack);
		print_scheduling(); // (its locks come before print_lock)
		print_processes();
		halt();
	}
}
