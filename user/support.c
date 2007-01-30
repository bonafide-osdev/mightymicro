//              ---- support.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

// A thread of a program, with a stack for when it's in the kernel
static thread_t *make_thread(process_t *p, pointer start, pointer stack){
	pointer kernel_stack = mm_valloc(STACK_SIZE);
	if(kernel_stack == 0){
		return NULL;
	}
	thread_t *t = user_thread_create(p, start, kernel_stack, STACK_SIZE, stack);
	if(t == NULL){
		mm_free(kernel_stack);
	}
	return t;
}

cap_id thread_create(pointer start, pointer stack){
	cap_id cap = cap_create_empty(thread_cap_t);
	if(cap.id == 0){
		return cap;
	}
	thread_t *t = make_thread(running_proc(), start, stack);
	if(t == NULL){
		cap_destroy(cap);
		return (cap_id){ 0 };
	}
	cap_fill(cap, t);
	reschedule_thread(t);
	return cap;
}

cap_id us_process_create(bool force_local, pointer machine_type, size_t mt_size){
	(void)force_local; // (there's nowhere else yet)
	(void)machine_type;
	(void)mt_size;
	cap_id cap = cap_create_empty(process_cap_t);
	if(cap.id == 0){
		return cap;
	}
	process_t *p = process_create("a program");
	if(p == NULL){
		cap_destroy(cap);
		return (cap_id){ 0 };
	}
	cap_fill(cap, p);
	process_unuse(p); // (the cap keeps it)
	return cap;
}

// Share pages of this process's with another one. It can't write to them: it
// gets its own copy of a page if it tries
bool process_map(cap_id cap, pointer start, pointer lstart, size_t size){
	if(start % PAGE_SIZE != 0 || lstart % PAGE_SIZE != 0){
		return false;
	}
	process_t *to = cap_find_process(cap);
	if(to == NULL){
		return false;
	}
	bool ok = true;
	vus_falloc_for(to, start, size);
	for(pointer i = 0; i < size && ok; i += PAGE_SIZE){
		pointer page = paging_grab(lstart + i, false); // (another thread could free it)
		ok = (page != 0);
		if(ok){
			set_address_space(to);
			paging_map(start + i, page, USER_MODE | PRESENT);
			set_address_space(running_proc());
			mm_phys_free(page);
		}
	}
	process_unuse(to);
	return ok;
}

bool process_thread_create(cap_id cap, pointer start, pointer stack){
	process_t *p = cap_find_process(cap);
	if(p == NULL){
		return false;
	}
	thread_t *t = make_thread(p, start, stack);
	if(t != NULL){
		reschedule_thread(t);
	}
	process_unuse(p);
	return t != NULL;
}

pointer phys_grab_range(pointer start, size_t size){
	pointer address = vus_alloc(size);
	if(address == 0){
		return 0;
	}
	if(!mm_phys_grab_range(start, size)){
		vus_free(address, size);
		return 0;
	}
	paging_map_range(address, start, size);
	for(size_t i = 0; i < size; i += PAGE_SIZE){
		mm_phys_free(start + i); // (the mapping keeps it now)
	}
	return address;
}
