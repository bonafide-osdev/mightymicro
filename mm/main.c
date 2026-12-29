//              ---- main.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

pointer mm_us_map; // where is the map for user-space stored ?

bool mm_init(void){
	if(!mm_virt_init()) return false;
	regions_init();
	mm_us_map = mm_valloc(PAGE_SIZE);	
	return true;
}
