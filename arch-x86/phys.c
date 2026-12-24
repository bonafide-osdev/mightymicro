//              ---- phys.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// is copyright 2006 Henry Harrington, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

// initldr made these (they're described there, in phys.c):
static volatile pointer *volatile phys_stack; // the free pages
static pointer stack_end; // (its bottom: there are none when it gets here)
static u32 *phys_refcounter; // how many references there are to each page
#define NOT_RAM 0x80000000 // (part of the count) it's a device's: it's never given out

// Paging can need physical memory while it has its own lock, so nothing here can
// cause a page fault (which paging would deal with) while it has this one
static lock_t phys_lock;

// Have the page fault first, if there's going to be one: these stay mapped
static inline void touch(const volatile void *p){
	(void)*(const volatile u8 *)p;
}

bool mm_phys_is_info(pointer addr){
	return addr - (pointer)phys_refcounter < PHYS_REF_SIZE || stack_end - 1 - addr < PHYS_STACK_SIZE;
}

u32 mm_phys_reference(pointer page){
	touch(&phys_refcounter[page / PAGE_SIZE]);
	lock_grab(&phys_lock);
	u32 count = ++(phys_refcounter[page / PAGE_SIZE]);
	lock_release(&phys_lock);
	return count;
}

u32 mm_phys_refcount(pointer page){
	return *(volatile u32 *)&phys_refcounter[page / PAGE_SIZE] & ~NOT_RAM;
}

u32 mm_phys_unused(void){
	return (stack_end - (pointer)phys_stack) / sizeof(*phys_stack);
}

pointer mm_phys_alloc(void){
	lock_grab(&phys_lock);
	if((pointer)phys_stack == stack_end){
		lock_release(&phys_lock);
		return 0; // No pages available
	}
	pointer page = *phys_stack;
	*phys_stack = 0;
	++phys_stack;
	lock_release(&phys_lock);
	// (nobody else knows about it)
	u32 count = mm_phys_reference(page);
	assert(count == 1);
	return page;
}

bool mm_phys_free(pointer page){
	assert(page % PAGE_SIZE == 0);
	// The stack might need another page to grow into. That comes from the stack,
	// and other processors use it too, so look again at where it's got to
	volatile pointer *top;
	while(1){
		top = phys_stack - 1;
		touch(top);
		lock_grab(&phys_lock);
		if((pointer)(phys_stack - 1) / PAGE_SIZE == (pointer)top / PAGE_SIZE) break;
		lock_release(&phys_lock);
	}
	u32 *count = &phys_refcounter[page / PAGE_SIZE];
	assert((*count & ~NOT_RAM) != 0); // (it's free already)
	// Decrement reference and free if there are no more refs
	--*count;
	bool last = ((*count & ~NOT_RAM) == 0);
	if(*count == NOT_RAM){
		*count = 0;
	}else if(last){
		--phys_stack;
		*phys_stack = page;
	}
	lock_release(&phys_lock);
	return last;
}

bool mm_phys_grab_range(pointer start, size_t size){
	if(start % PAGE_SIZE != 0 || size == 0 || start > MAX_PHYS || size - 1 > MAX_PHYS - start){
		return false;
	}
	pointer first = start / PAGE_SIZE, last = (start + (size - 1)) / PAGE_SIZE;
	for(pointer page = first; page <= last; page++){
		touch(&phys_refcounter[page]);
	}
	lock_grab(&phys_lock);
	bool unused = true;
	for(pointer page = first; page <= last && unused; page++){
		unused = (phys_refcounter[page] == 0);
	}
	if(unused){
		for(pointer page = first; page <= last; page++){
			phys_refcounter[page] = NOT_RAM | 1;
		}
		// What's RAM is on the stack. The top one replaces it (this has looked at
		// that one already)
		for(volatile pointer *p = phys_stack; (pointer)p != stack_end; p++){
			pointer page = *p / PAGE_SIZE;
			if(page >= first && page <= last){
				phys_refcounter[page] = 1;
				*p = *phys_stack;
				*phys_stack = 0;
				++phys_stack;
			}
		}
	}
	lock_release(&phys_lock);
	return unused;
}

bool __attribute__((section("init"))) mm_phys_init(void){
	lock_init(&phys_lock);
	phys_stack = (pointer *)mb_info->phys_stack;
	stack_end = (mb_info->phys_stack / PHYS_STACK_SIZE + 1) * PHYS_STACK_SIZE;
	phys_refcounter = (u32 *)mb_info->phys_ref;
	return true;
}
