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

// Which pages an address range covers. false if it isn't all user memory
static bool find_pages(pointer address, size_t size, size_t *page, size_t *count){
	if(!check_addr(address, size)){
		return false;
	}
	*page = (address - system.u_virt_start) / PAGE_SIZE;
	*count = (address + size - 1 - system.u_virt_start) / PAGE_SIZE + 1 - *page;
	return true;
}

pointer vus_alloc(size_t size){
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
			set_pages(p, page + 1 - wanted, wanted, true);
			found = system.u_virt_start + (page + 1 - wanted) * PAGE_SIZE;
			break;
		}
	}
	lock_release(&p->vmc_lock);
	return found;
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
	if(unused){
		set_pages(p, page, count, true);
	}
	lock_release(&p->vmc_lock);
	return unused;
}

void vus_free(pointer address, size_t size){
	size_t page, count;
	if(running_thread() == NULL || !find_pages(address, size, &page, &count)){
		return;
	}
	process_t *p = running_proc();
	lock_grab(&p->vmc_lock);
	for(size_t i = page; i < page + count; i++){
		paging_unmap(system.u_virt_start + i * PAGE_SIZE); // (so it's 0 the next time)
	}
	set_pages(p, page, count, false);
	lock_release(&p->vmc_lock);
}
