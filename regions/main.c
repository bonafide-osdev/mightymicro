//              ---- main.c ----
// this source code (making up part of the MM kernel)
// is copyright 2008 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

// Which of a region's entries is for an address
#define INDEX(virt, level) (((virt) / REGION_SPAN(level)) % REGION_ENTRIES)

// For all of the regions. (The heap's locks and paging's can be grabbed while this is
// held, but not the other way around: so nothing here can be used by those)
static lock_t regions_lock;

void regions_init(void){
	lock_init(&regions_lock);
}

static mem_region *region_new(u32 level, size_t entries){
	mem_region *mr = (mem_region *)mm_malloc(sizeof(mem_region));
	if(mr == NULL){
		return NULL;
	}
	pointer phys;
	mr->references = 1;
	mr->level = level;
	mr->entries = entries;
	mr->pages = (pointer *)paging_new_page(&phys);
	mr->table = (pointer *)paging_new_page(&mr->phys);
	if(mr->pages == NULL || mr->table == NULL){
		if(mr->pages != NULL) mm_free((pointer)mr->pages);
		if(mr->table != NULL) mm_free((pointer)mr->table);
		mm_free((pointer)mr);
		return NULL;
	}
	return mr;
}

// (These are all with regions_lock)

// Nothing can be using it when its last reference goes: the processors have been told
static void release(mem_region *mr){
	if(--mr->references > 0){
		return;
	}
	for(size_t i = 0; i < mr->entries; i++){
		if(mr->level > 1){
			if(mr->children[i] != NULL) release(mr->children[i]);
		}else if(mr->pages[i] != 0){
			mm_phys_free(mr->pages[i] & PAGE_MASK);
		}
	}
	mm_free((pointer)mr->pages);
	mm_free((pointer)mr->table);
	mm_free((pointer)mr);
}

static void set_child(mem_region *mr, size_t i, mem_region *child){
	mr->children[i] = child;
	mr->table[i] = (child == NULL) ? 0 : arch_region_table(child->phys);
}

// The region of a level that has an address. make: if there isn't one, make it. NULL if
// there isn't (or there's no memory)
static mem_region *find(mem_region *as, pointer virt, u32 level, bool make){
	mem_region *mr = as;
	while(mr != NULL && mr->level > level){
		size_t i = INDEX(virt, mr->level);
		if(i >= mr->entries){
			return NULL; // (it's the kernel's)
		}
		if(mr->children[i] == NULL && make){
			mem_region *child = region_new(mr->level - 1, REGION_ENTRIES);
			if(child != NULL) set_child(mr, i, child);
		}
		mr = mr->children[i];
	}
	return mr;
}

static bool map(mem_region *as, pointer virt, pointer phys, u32 flags){
	mem_region *mr = find(as, virt, 1, true);
	if(mr == NULL){
		return false;
	}
	size_t i = INDEX(virt, 1);
	pointer old = mr->pages[i];
	mm_phys_reference(phys);
	mr->pages[i] = phys | flags;
	mr->table[i] = arch_region_page(phys, (flags & MR_WRITE) && !(flags & MR_COW));
	if(old != 0){ // (not until nothing can be using it)
		paging_flush(virt);
		mm_phys_free(old & PAGE_MASK);
	}
	return true;
}

static bool fault(mem_region *as, pointer virt, bool write){
	if(virt < system.u_virt_start || virt >= system.u_virt_stop){
		return false;
	}
	virt &= PAGE_MASK;
	mem_region *mr = find(as, virt, 1, false);
	pointer entry = (mr == NULL) ? 0 : mr->pages[INDEX(virt, 1)];
	if(entry != 0 && (!write || ((entry & MR_WRITE) && !(entry & MR_COW)))){
		return true; // (another processor could have just done it)
	}
	if(entry != 0 && !(entry & MR_COW)){
		return false; // (it can't be written to)
	}
	pointer page = mm_phys_alloc();
	if(page == 0){
		return false;
	}
	// (it's filled in before it's mapped, as then other processors can use it)
	pointer from = entry & PAGE_MASK;
	paging_fill(page, (entry == 0) ? NULL : &from);
	bool mapped = map(as, virt, page, MR_READ | MR_WRITE);
	mm_phys_free(page); // (the region keeps it now)
	return mapped;
}

static size_t count(const mem_region *mr){
	size_t pages = 0;
	for(size_t i = 0; i < mr->entries; i++){
		if(mr->level == 1){
			pages += (mr->pages[i] != 0);
		}else if(mr->children[i] != NULL){
			pages += count(mr->children[i]);
		}
	}
	return pages;
}

mem_region *region_create_address_space(void){
	mem_region *as = region_new(LEVELS, (system.u_virt_stop - 1) / REGION_SPAN(LEVELS) + 1);
	if(as != NULL){
		paging_add_kernel(as->table, as->phys);
	}
	return as;
}

void region_empty(mem_region *as){
	lock_grab(&regions_lock);
	for(size_t i = 0; i < as->entries; i++){
		as->table[i] = 0;
	}
	paging_flush(FLUSH_ALL);
	for(size_t i = 0; i < as->entries; i++){
		mem_region *child = as->children[i];
		as->children[i] = NULL;
		if(child != NULL) release(child);
	}
	lock_release(&regions_lock);
}

void region_free_address_space(mem_region *as){
	region_empty(as);
	region_release(as);
}

size_t region_used(mem_region *as){
	lock_grab(&regions_lock);
	size_t pages = count(as);
	lock_release(&regions_lock);
	return pages * PAGE_SIZE;
}

bool region_map(mem_region *as, pointer virt, pointer phys, u32 flags){
	assert(virt % PAGE_SIZE == 0 && phys % PAGE_SIZE == 0);
	lock_grab(&regions_lock);
	bool ok = map(as, virt, phys, flags | MR_READ);
	lock_release(&regions_lock);
	return ok;
}

void region_unmap(mem_region *as, pointer virt){
	lock_grab(&regions_lock);
	mem_region *mr = find(as, virt, 1, false);
	size_t i = INDEX(virt, 1);
	if(mr != NULL && mr->pages[i] != 0){
		pointer old = mr->pages[i];
		mr->pages[i] = 0;
		mr->table[i] = 0;
		paging_flush(virt);
		mm_phys_free(old & PAGE_MASK);
	}
	lock_release(&regions_lock);
}

bool region_fault(mem_region *as, pointer virt, bool write){
	lock_grab(&regions_lock);
	bool ok = fault(as, virt, write);
	lock_release(&regions_lock);
	return ok;
}

pointer region_grab(mem_region *as, pointer virt, bool write){
	pointer page = 0;
	lock_grab(&regions_lock);
	if(fault(as, virt, write)){
		page = find(as, virt, 1, false)->pages[INDEX(virt, 1)] & PAGE_MASK;
		mm_phys_reference(page);
	}
	lock_release(&regions_lock);
	return page;
}

mem_region *region_create_shared(void){
	return region_new(1, REGION_ENTRIES);
}

void region_release(mem_region *mr){
	lock_grab(&regions_lock);
	release(mr);
	lock_release(&regions_lock);
}

bool region_share(mem_region *as, pointer virt, mem_region *mr){
	assert(virt % SHARE_SIZE == 0);
	lock_grab(&regions_lock);
	mem_region *parent = find(as, virt, 2, mr != NULL);
	if(parent != NULL){
		size_t i = INDEX(virt, 2);
		mem_region *old = parent->children[i];
		if(mr != NULL) mr->references++;
		set_child(parent, i, mr);
		if(old != NULL){
			paging_flush(FLUSH_ALL);
			release(old);
		}
	}
	lock_release(&regions_lock);
	return parent != NULL || mr == NULL;
}
