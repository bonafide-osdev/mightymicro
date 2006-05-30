//              ---- bfos-arch.h ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)
#include "bfos-all.h"

#include <malloc.h>

bool arch_system_init(void){
	// basically we setup everything that is arch-dependant here
	// that is: 
	// physical memory
	// pointers to user/kernel virtual memory areas
	system.k_virt_start = (pointer)malloc(0x1001000);
	if(system.k_virt_start == (pointer)NULL){
		debug_printf("k_virt_start failed\n");
		return false;
	}
	system.k_virt_start += (PAGE_SIZE - 1);
	system.k_virt_start -= system.k_virt_start % PAGE_SIZE;
	system.k_virt_stop = system.k_virt_start + 0x1000000;
	
	system.u_virt_start = (pointer)malloc(0x10001000);
	if(system.u_virt_start == (pointer)NULL){
		debug_printf("u_virt_start failed\n");
		return false;
	}
	system.u_virt_start += (PAGE_SIZE - 1);
	system.u_virt_start -= system.u_virt_start % PAGE_SIZE;
	system.u_virt_stop = system.u_virt_start + 0x10000000;
	
	// paging on
	// interrupts on
	// smp (if avaliable)
	system.cpu = malloc(sizeof(cpu_t *));
	system.cpu_c = 1;
	system.cpu[0] = malloc(sizeof(cpu_t));
	system.cpu[0]->running = NULL;
	// io controls
	// time
	return true;
}

bool arch_task_init(void){
	return true;
}

// (There's one address space, and it's Linux's to map: pages are copied)
bool map_page(pointer vaddr, pointer paddr, pointer flags){
	(void)flags;
	memcpy((void *)vaddr, (void *)paddr, PAGE_SIZE);
	return true;
}

bool unmap_page(pointer addr){
	(void)addr;
	return true;
}

pointer paddr_page(pointer vaddr){
	return vaddr;
}

bool arch_thread_create(thread_t *thread, void (*start)(thread_t *), pointer stack){
	(void)thread;
	(void)start;
	(void)stack;
	return true; // (it doesn't run yet)
}
