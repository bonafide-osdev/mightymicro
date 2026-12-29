//              ---- paging.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

// (There's one address space, and it's Linux's to map: pages are copied)
bool paging_map(pointer vaddr, pointer paddr, pointer flags){
	(void)flags;
	memcpy((void *)vaddr, (void *)paddr, PAGE_SIZE);
	return true;
}

void paging_unmap(pointer addr){
	(void)addr;
}

size_t paging_unmap_pages(pointer addr, size_t pages){
	size_t unused = 0;
	for(size_t i = 0; i < pages; i++){
		if(paging_phys_addr(addr + i * PAGE_SIZE) == 0){
			unused++;
		}else{
			paging_unmap(addr + i * PAGE_SIZE);
		}
	}
	return unused;
}

pointer paging_phys_addr(pointer vaddr){
	return vaddr;
}

// How many references there are to each page (what's told apart is only where they are)
#define PAGES 1024
static struct { pointer page; u32 count; } pages[PAGES];

// (page 0: the first that isn't used)
static size_t find(pointer page){
	size_t i = 0;
	while(i < PAGES && ((page == 0) ? pages[i].count != 0 : (pages[i].count == 0 || pages[i].page != page))) i++;
	return i;
}

u32 mm_phys_reference(pointer page){
	size_t i = find(page);
	if(i == PAGES){
		i = find(0);
		assert(i < PAGES);
		pages[i].page = page;
	}
	return ++pages[i].count;
}

u32 mm_phys_refcount(pointer page){
	size_t i = find(page);
	return (i == PAGES) ? 0 : pages[i].count;
}

u32 mm_phys_unused(void){
	u32 unused = 0;
	for(size_t i = 0; i < PAGES; i++){
		unused += (pages[i].count == 0);
	}
	return unused;
}

static size_t promised;

size_t mm_phys_promised(void){
	return promised;
}

bool mm_phys_promise(size_t count){
	if(promised + count > mm_phys_unused()) return false;
	promised += count;
	return true;
}

void mm_phys_unpromise(size_t count){
	assert(promised >= count);
	promised -= count;
}

// (Linux finds the heap's)
bool paging_promise(size_t count){
	(void)count;
	return true;
}

void paging_unpromise(size_t count){
	(void)count;
}

pointer mm_phys_alloc(void){
	pointer page = mm_valloc(PAGE_SIZE);
	if(page != 0) mm_phys_reference(page);
	return page;
}

bool mm_phys_free(pointer page){
	size_t i = find(page);
	assert(i < PAGES);
	if(--pages[i].count > 0) return false;
	mm_free(page);
	return true;
}

pointer paging_new_page(pointer *phys){
	*phys = mm_valloc(PAGE_SIZE);
	if(*phys != 0) memset((void *)*phys, 0, PAGE_SIZE);
	return *phys;
}

void paging_fill(pointer page, const pointer *from){
	if(from == NULL){
		memset((void *)page, 0, PAGE_SIZE);
	}else{
		memcpy((void *)page, (void *)*from, PAGE_SIZE);
	}
}

void paging_add_kernel(pointer *table, pointer phys){
	(void)table;
	(void)phys;
}

void paging_flush(pointer virt){
	(void)virt;
}
