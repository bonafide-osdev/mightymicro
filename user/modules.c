//              ---- modules.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

bool module_details(pointer index, pointer name, size_t name_length, pointer module_size){
	if(index >= system.mod_c){
		return false;
	}
	const mod_t *mod = &system.mods[index];
	size_t length = strlen(mod->name);
	if(length > name_length - 1){
		length = name_length - 1;
	}
	memcpy((void *)name, mod->name, length);
	((char *)name)[length] = '\0';
	*(size_t *)module_size = mod->end - mod->start;
	return true;
}

// (It can't write to them: it gets its own copy of a page if it tries)
bool module_map(pointer index, pointer vaddr, size_t size){
	if(index >= system.mod_c || vaddr % PAGE_SIZE != 0){
		return false;
	}
	const mod_t *mod = &system.mods[index];
	if(size > mod->end - mod->start){
		size = mod->end - mod->start;
	}
	for(pointer i = 0; i < size; i += PAGE_SIZE){ // (modules start on a page)
		if(!region_map(running_proc()->address_space, vaddr + i, mod->start + i, MR_COW)){
			return false;
		}
	}
	return true;
}
