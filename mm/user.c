//              ---- user.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

// Each process has a map of its memory (vmc_page), with a bit for each page:
// 1 if it's in use

static inline bool page_used(process_t *p, size_t page){
	return (((u32 *)p->vmc_page)[page / 32] >> (page % 32)) & 1;
}

static void set_pages(process_t *p, size_t page, size_t count, bool used){
	for(; count > 0; page++, count--){
		if(used){
			((u32 *)p->vmc_page)[page / 32] |= 1u << (page % 32);
		}else{
			((u32 *)p->vmc_page)[page / 32] &= ~(1u << (page % 32));
		}
	}
}

static inline bool is_shared(process_t *p, size_t table){
	return (p->shared[table / 32] >> (table % 32)) & 1;
}

// Which pages an address range covers. false if it isn't all user memory
static bool find_pages(pointer address, size_t size, size_t *page, size_t *count){
	if(!check_addr(address, size)){
		return false;
	}
	*page = (address - system.u_virt_start) / PAGE_SIZE;
	*count = (address + size - 1 - system.u_virt_start) / PAGE_SIZE + 1 - *page;
	return true;
}

// (needed: there has to be memory for it. later: but not for this many of its pages, from the start)
static pointer find_space(size_t size, bool needed, size_t later){
	if(size == 0 || running_thread() == NULL){
		return 0;
	}
	process_t *p = running_proc();
	size_t pages = (system.u_virt_stop - system.u_virt_start) / PAGE_SIZE;
	size_t wanted = (size - 1) / PAGE_SIZE + 1;
	pointer found = 0;
	lock_grab(&p->vmc_lock);
	for(size_t page = 0, unused = 0; page < pages; page++){
		unused = page_used(p, page) ? 0 : unused + 1;
		if(unused == wanted){
			page = page + 1 - wanted;
			pointer address = system.u_virt_start + page * PAGE_SIZE;
			if(region_promise(p->address_space, address, wanted, false) &&
			   (!needed || region_promise(p->address_space, address + later * PAGE_SIZE, wanted - later, true))){
				if(later > 0) region_later(p->address_space, address, later);
				set_pages(p, page, wanted, true);
				found = address;
			}
			break;
		}
	}
	lock_release(&p->vmc_lock);
	return found;
}

pointer vus_alloc(size_t size, size_t later){
	return (later < size) ? find_space(size, true, later / PAGE_SIZE) : 0;
}

pointer vus_alloc_space(size_t size){
	return find_space(size, false, 0);
}

void vus_free_space(pointer address, size_t size){
	size_t page, count;
	if(find_pages(address, size, &page, &count)){
		lock_grab(&running_proc()->vmc_lock);
		set_pages(running_proc(), page, count, false);
		lock_release(&running_proc()->vmc_lock);
	}
}

bool vus_falloc(pointer start, size_t size){
	return running_thread() != NULL && vus_falloc_for(running_proc(), start, size);
}

bool vus_falloc_for(process_t *p, pointer start, size_t size){
	size_t page, count;
	if(!find_pages(start, size, &page, &count)){
		return false;
	}
	bool unused = true;
	lock_grab(&p->vmc_lock);
	for(size_t i = 0; i < count && unused; i++){
		unused = !page_used(p, page + i);
	}
	unused = unused && region_promise(p->address_space, system.u_virt_start + page * PAGE_SIZE, count, true);
	if(unused){
		set_pages(p, page, count, true);
	}
	lock_release(&p->vmc_lock);
	return unused;
}

// (with vmc_lock) Is this page in use ? If not, it is now, if there's memory for it
static bool use_page(process_t *p, pointer address){
	size_t page = (address - system.u_virt_start) / PAGE_SIZE;
	if(page_used(p, page)){
		return true;
	}
	if(!region_promise(p->address_space, address & PAGE_MASK, 1, true)){
		return false;
	}
	set_pages(p, page, 1, true);
	return true;
}

bool vus_fault(process_t *p, pointer address, bool write){
	if(!check_addr(address, 1)){
		return false;
	}
	lock_grab(&p->vmc_lock);
	bool ok = use_page(p, address) && region_fault(p->address_space, address, write);
	lock_release(&p->vmc_lock);
	return ok;
}

pointer vus_grab(process_t *p, pointer address, bool write){
	if(!check_addr(address, 1)){
		return 0;
	}
	lock_grab(&p->vmc_lock);
	pointer page = use_page(p, address) ? region_grab(p->address_space, address, write) : 0;
	lock_release(&p->vmc_lock);
	return page;
}

bool vus_map(process_t *p, pointer address, pointer phys, u32 flags){
	if(!check_addr(address, PAGE_SIZE)){
		return false;
	}
	size_t page = (address - system.u_virt_start) / PAGE_SIZE;
	lock_grab(&p->vmc_lock);
	bool ok = region_map(p->address_space, address, phys, flags | (page_used(p, page) ? 0 : MR_NEW));
	if(ok){
		set_pages(p, page, 1, true);
	}
	lock_release(&p->vmc_lock);
	return ok;
}

void vus_empty(process_t *p){
	lock_grab(&p->vmc_lock);
	region_empty(p->address_space);
	set_pages(p, 0, (system.u_virt_stop - system.u_virt_start) / PAGE_SIZE, false);
	lock_release(&p->vmc_lock);
}

bool vus_free(pointer address, size_t size){
	size_t page, count;
	if(running_thread() == NULL || !find_pages(address, size, &page, &count)){
		return false;
	}
	process_t *p = running_proc();
	lock_grab(&p->vmc_lock);
	for(size_t table = address / SHARE_SIZE; table <= (address + size - 1) / SHARE_SIZE; table++){
		if(is_shared(p, table)){ // (the other process still has these pages)
			lock_release(&p->vmc_lock);
			return false;
		}
	}
	for(size_t i = page; i < page + count; i++){
		if(!page_used(p, i)){
			lock_release(&p->vmc_lock);
			return false;
		}
	}
	for(size_t i = page; i < page + count; i++){
		region_unmap(p->address_space, system.u_virt_start + i * PAGE_SIZE); // (so it's 0 the next time)
	}
	set_pages(p, page, count, false);
	lock_release(&p->vmc_lock);
	return true;
}

#define SHARE_PAGES (SHARE_SIZE / PAGE_SIZE)

static bool all_unused(process_t *p, size_t page, size_t count){
	for(size_t i = page; i < page + count; i++){
		if(page_used(p, i)){
			return false;
		}
	}
	return true;
}

pointer vus_alloc_shared(process_t *a, process_t *b){
	process_t *first = (pointer)a < (pointer)b ? a : b;
	process_t *second = (first == a) ? b : a;
	pointer found = 0;
	lock_grab(&first->vmc_lock);
	lock_grab(&second->vmc_lock); // (it can be the same one)
	pointer address = (system.u_virt_start + SHARE_SIZE - 1) & ~(pointer)(SHARE_SIZE - 1);
	for(; address < system.u_virt_stop && system.u_virt_stop - address >= SHARE_SIZE; address += SHARE_SIZE){
		size_t page = (address - system.u_virt_start) / PAGE_SIZE;
		size_t table = address / SHARE_SIZE;
		if(all_unused(a, page, SHARE_PAGES) && all_unused(b, page, SHARE_PAGES)){
			set_pages(a, page, SHARE_PAGES, true);
			set_pages(b, page, SHARE_PAGES, true);
			a->shared[table / 32] |= 1u << (table % 32);
			b->shared[table / 32] |= 1u << (table % 32);
			found = address;
			break;
		}
	}
	lock_release(&second->vmc_lock);
	lock_release(&first->vmc_lock);
	return found;
}

void vus_free_shared(process_t *p, pointer address){
	size_t table = address / SHARE_SIZE;
	lock_grab(&p->vmc_lock);
	p->shared[table / 32] &= ~(1u << (table % 32));
	set_pages(p, (address - system.u_virt_start) / PAGE_SIZE, SHARE_PAGES, false);
	lock_release(&p->vmc_lock);
}

size_t vus_used(process_t *p){
	size_t used = 0;
	lock_grab(&p->vmc_lock);
	for(size_t page = 0; page < (system.u_virt_stop - system.u_virt_start) / PAGE_SIZE; page++){
		used += page_used(p, page);
	}
	lock_release(&p->vmc_lock);
	return used * PAGE_SIZE;
}
