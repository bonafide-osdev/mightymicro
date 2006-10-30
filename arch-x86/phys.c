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

u32 mm_phys_reference(pointer page){
	return ++(phys_refcounter[page / PAGE_SIZE]);
}

u32 mm_phys_refcount(pointer page){
	return phys_refcounter[page / PAGE_SIZE];
}

pointer mm_phys_alloc(void){
	if((pointer)phys_stack % 0x400000 == 0){
		return 0; // No pages available
	}
	pointer page = *phys_stack;
	*phys_stack = 0;
	++phys_stack;
	assert(mm_phys_reference(page) == 1);
	return page;
}

bool mm_phys_free(pointer page){
	assert(page % PAGE_SIZE == 0);
	assert(mm_phys_refcount(page) != 0); // (it's free already)
	// Decrement reference and free if there are no more refs
	if(--phys_refcounter[page / PAGE_SIZE] != 0){
		return false;
	}
	// Warning: This is carefully written so that pagefault_handler can allocate pages for the stack
	*(phys_stack-1) = *(phys_stack-1);
	__asm__ volatile("" ::: "memory");
	--phys_stack;
	*phys_stack = page;
	return true;
}

bool __attribute__((section("init"))) mm_phys_init(void){
	phys_stack = (pointer *)mb_info->phys_stack;
	phys_refcounter = (u32 *)mb_info->phys_ref;
	return true;
}
