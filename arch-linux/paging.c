//              ---- paging.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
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

pointer paging_create_dir(void){
	return 1; // (that one)
}

pointer paging_phys_addr(pointer vaddr){
	return vaddr;
}

// (there's nobody to share it with)
pointer paging_new_table(void){
	return 0;
}

void paging_free_table(pointer table){
	(void)table;
}

void paging_set_table(struct process_s *p, pointer virt, pointer table, bool empty){
	(void)p;
	(void)virt;
	(void)table;
	(void)empty;
}

size_t paging_user_size(struct process_s *p){
	(void)p;
	return 0;
}

void paging_free_user(struct process_s *p){
	(void)p;
}

void paging_free_dir(pointer page_directory){
	(void)page_directory;
}
