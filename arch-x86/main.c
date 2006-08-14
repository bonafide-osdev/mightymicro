//              ---- main.c ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

// start.s jumps the BP to here
void __attribute__((section("init"))) entry(void){
	main();
	halt();
}

// start.s jumps the AP's here
void smp_entry(void){
	halt();
}

void halt(void){
	while(1) __asm__ volatile("cli; hlt");
}

// (needs paging, and to find the memory)
bool __attribute__((section("init"))) arch_system_init(void){
	return paging_init();
}
