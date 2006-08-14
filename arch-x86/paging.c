//              ---- paging.c ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

pointer *kernel_pd;

// (none of this is written yet)

bool paging_init(void){
	return false;
}

bool map_page(pointer vaddr, pointer paddr, pointer flags){
	(void)vaddr;
	(void)paddr;
	(void)flags;
	return false;
}

bool unmap_page(pointer addr){
	(void)addr;
	return false;
}

pointer paddr_page(pointer vaddr){
	(void)vaddr;
	return 0;
}

void set_address_space(struct process_s * process){
	(void)process;
}
