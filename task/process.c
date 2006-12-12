//              ---- process.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

process_t *process_create(void){
	process_t *p = (process_t *)mm_malloc(sizeof(process_t));
	if(p == NULL) return NULL;
	p->priority = finished_soon; // my priority
	p->thread = NULL; // my threads
	size_t map_size = (system.u_virt_stop - system.u_virt_start) / PAGE_SIZE / 8; // (a bit for each page)
	p->vmc_page = mm_valloc(map_size); // setup a virtual memory map
	p->caps = cap_create_table();
	p->page_directory = (p->vmc_page == 0 || p->caps == NULL) ? 0 : paging_create_dir();
	if(p->page_directory == 0){
		if(p->vmc_page != 0) mm_free(p->vmc_page);
		if(p->caps != NULL){
			mm_free((pointer)p->caps->table);
			mm_free((pointer)p->caps);
		}
		mm_free((pointer)p);
		return NULL;
	}
	memset((void *)p->vmc_page, 0, map_size);
	memset(p->shared, 0, sizeof(p->shared));
	lock_init(&p->vmc_lock);
	p->ipc_queue.heap = NULL;
	p->ipc_wakes = 0;

	lock_grab(&system.process_l);
	p->prev = NULL;
	p->next = system.process;
	if(p->next) p->next->prev = p;
	system.process = p;
	lock_release(&system.process_l);
	return p;
}
