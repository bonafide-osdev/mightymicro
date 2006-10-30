//              ---- phys.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// is copyright 2006 Henry Harrington, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

// initldr made these (they're described there, in phys.c):
static volatile pointer *volatile phys_stack; // the free pages. It ends on 4 meg
static u32 *phys_refcounter; // how many references there are to each page

// Paging can need physical memory while it has its own lock, so nothing here can
// cause a page fault (which paging would deal with) while it has this one
static lock_t phys_lock;

// Have the page fault first, if there's going to be one: these stay mapped
static inline void touch(volatile u32 *p){
	(void)*p;
}

u32 mm_phys_reference(pointer page){
	touch(&phys_refcounter[page / PAGE_SIZE]);
	lock_grab(&phys_lock);
	u32 count = ++(phys_refcounter[page / PAGE_SIZE]);
	lock_release(&phys_lock);
	return count;
}

u32 mm_phys_refcount(pointer page){
	return *(volatile u32 *)&phys_refcounter[page / PAGE_SIZE];
}

pointer mm_phys_alloc(void){
	lock_grab(&phys_lock);
	if((pointer)phys_stack % 0x400000 == 0){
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
	assert(phys_refcounter[page / PAGE_SIZE] != 0); // (it's free already)
	// Decrement reference and free if there are no more refs
	bool last = (--phys_refcounter[page / PAGE_SIZE] == 0);
	if(last){
		--phys_stack;
		*phys_stack = page;
	}
	lock_release(&phys_lock);
	return last;
}

bool __attribute__((section("init"))) mm_phys_init(void){
	lock_init(&phys_lock);
	phys_stack = (pointer *)mb_info->phys_stack;
	phys_refcounter = (u32 *)mb_info->phys_ref;
	return true;
}
