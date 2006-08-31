//              ---- phys.c ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// is copyright 2006 Henry Harrington, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

// These are after the kernel's virtual memory (see paging_init)
#define PMM_REFCOUNT_BASE 0x7800000 // 4 meg: enough for every page there can be
#define PMM_STACK_TOP (0x8000000 - 4)

extern char end[]; // (the kernel's)

static pointer mem_bottom; // the first page that nothing's in
static pointer mem_top;

bool __attribute__((section("init"))) mm_phys_init_first(void){
	// WARNING NOT PLATFORM INDEPENDANT REPLACE ME NOW!!!!
	// FIXME: Process the memory map
	// (what GRUB says is in the first meg, which paging_init unmaps)
	mem_top = (mb_info->mem_upper + 1024) * 1024;
	mem_bottom = (pointer)end;
	if(mb_info->flags & (1<<3) && mb_info->module_count > 0){
		mem_bottom = mb_info->modules[mb_info->module_count - 1].module_end;
	}
	mem_bottom = (mem_bottom + PAGE_SIZE - 1) & PAGE_MASK;
	return mem_bottom < mem_top;
}

pointer __attribute__((section("init"))) mm_phys_alloc_pre(void){
	if(mem_bottom >= mem_top){
		debug_printf("PMM: sys failure\n phys_alloc_pre has NO memory!!!\n");
		return 0;
	}
	pointer page = mem_bottom;
	mem_bottom += PAGE_SIZE;
	return page;
}

// The free pages
static volatile pointer *volatile phys_stack = (pointer *)PMM_STACK_TOP;
static u32 *phys_refcounter = (u32 *)PMM_REFCOUNT_BASE;

u32 mm_phys_reference(pointer page){
	return ++(phys_refcounter[page / PAGE_SIZE]);
}

u32 mm_phys_refcount(pointer page){
	return phys_refcounter[page / PAGE_SIZE];
}

pointer mm_phys_alloc(void){
	if(phys_stack == (pointer *)PMM_STACK_TOP){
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
	// we need to map ourselfs in some memory: the first page of each (the
	// rest are mapped when they're used). The counts are first, as
	// paging_map uses them
	pointer counts = mm_phys_alloc_pre(), stack = mm_phys_alloc_pre();
	if(counts == 0 || stack == 0){
		return false;
	}
	paging_map(PMM_REFCOUNT_BASE, counts, WRITABLE | PRESENT);
	memset((void *)PMM_REFCOUNT_BASE, 0, PAGE_SIZE); // (it's not from pagefault_handler, which would have)
	paging_map(PMM_STACK_TOP & PAGE_MASK, stack, WRITABLE | PRESENT);

	pointer i;
	// The kernel, its page tables and what's below them always stay in use
	for(i = 0; i < mem_bottom; i += PAGE_SIZE){
		mm_phys_reference(i);
	}
	for(; i < mem_top; i += PAGE_SIZE){
		mm_phys_reference(i);
		mm_phys_free(i);
	}
	return true;
}
