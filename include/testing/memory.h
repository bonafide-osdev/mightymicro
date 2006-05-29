//
// Code to help test things that use the MM.
//

#ifndef testing_memory_h
#define testing_memory_h

#include "bfos-all.h"
#include <sys/mman.h>

// Pretend that we have some amount of memory in the system.
static void sys_init(size_t phys, size_t kernel, size_t user) {
	system.mem_size = phys;
	system.k_virt_start = (pointer)mmap(0, kernel,
		PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS,
		0, 0);
	system.k_virt_stop = system.k_virt_start + kernel;

	system.u_virt_start = (pointer)mmap(0, user,
		PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS,
		0, 0);
	system.u_virt_stop = system.u_virt_start + user;
}

// Free the system memory.
static void sys_done() {
	munmap((void *)system.k_virt_start,
		system.k_virt_stop - system.k_virt_start);
	munmap((void *)system.u_virt_start,
		system.u_virt_stop - system.u_virt_start);
	system.k_virt_start = system.k_virt_stop = 0;
	system.u_virt_start = system.u_virt_stop = 0;
}

#endif
