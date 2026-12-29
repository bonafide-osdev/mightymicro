//              ---- support.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

cap_id thread_create(pointer start, pointer stack){
	return program_thread_create(running_proc(), start, stack);
}

cap_id us_process_create(bool force_local, pointer machine_type, size_t mt_size){
	(void)force_local; // (there's nowhere else yet)
	(void)machine_type;
	(void)mt_size;
	cap_id cap = cap_create_empty(running_proc(), process_cap_t);
	if(cap.id == 0){
		return cap;
	}
	process_t *p = process_create("a program");
	if(p == NULL){
		cap_destroy(cap);
		return (cap_id){ 0 };
	}
	cap_fill(running_proc(), cap, p);
	process_unuse(p); // (the cap keeps it)
	return cap;
}

// Share pages of this process's with another one. It can't write to them: it
// gets its own copy of a page if it tries. (read_only: it won't, so there doesn't have to
// be any memory for that)
bool process_map(cap_id cap, pointer start, pointer lstart, size_t size, bool read_only){
	if(start % PAGE_SIZE != 0 || lstart % PAGE_SIZE != 0){
		return false;
	}
	process_t *to = cap_find_process(cap);
	if(to == NULL){
		return false;
	}
	bool ok = true;
	for(pointer i = 0; i < size && ok; i += PAGE_SIZE){
		pointer page = vus_grab(running_proc(), lstart + i, false); // (another thread could free it)
		ok = (page != 0);
		if(ok){
			ok = vus_map(to, start + i, page, read_only ? MR_READ : MR_COW);
			mm_phys_free(page);
		}
	}
	process_unuse(to);
	return ok;
}

// Have the pages at vfrom at vto too
bool virt_copy(pointer vto, pointer vfrom, size_t size){
	if(vto % PAGE_SIZE != 0 || vfrom % PAGE_SIZE != 0){
		return false;
	}
	process_t *p = running_proc();
	bool ok = true;
	for(pointer i = 0; i < size && ok; i += PAGE_SIZE){
		pointer page = vus_grab(p, vfrom + i, true);
		ok = (page != 0);
		if(ok){
			ok = vus_map(p, vto + i, page, MR_WRITE);
			mm_phys_free(page);
		}
	}
	return ok;
}

bool process_thread_create(cap_id cap, pointer start, pointer stack){
	process_t *p = cap_find_process(cap);
	if(p == NULL){
		return false;
	}
	cap_id thread = program_thread_create(p, start, stack);
	process_unuse(p);
	return thread.id != 0;
}

// Let a process do some of what this one can (so whoever makes one decides, and nobody can get more than they have). It
// can't have started yet: a thread keeps what it's made with
bool process_allow(cap_id cap, pointer rights){
	process_t *p = cap_find_process(cap);
	if(p == NULL){
		return false;
	}
	lock_grab(&system.process_l);
	const bool ok = p->thread == NULL && (rights & ~(pointer)running_proc()->rights) == 0;
	if(ok){
		p->rights |= rights;
	}
	lock_release(&system.process_l);
	process_unuse(p);
	return ok;
}

bool us_process_kill(cap_id cap){
	process_t *p = cap_find_process(cap);
	if(p == NULL){
		return false;
	}
	process_kill(p);
	process_unuse(p);
	return true;
}

pointer phys_grab_range(pointer start, size_t size, bool combining){
	pointer address = vus_alloc_space(size);
	if(address == 0){
		return 0;
	}
	if(!mm_phys_grab_range(start, size)){
		vus_free_space(address, size);
		return 0;
	}
	// (it could be a device's own memory, which nobody else would be given anyway)
	const bool keep = mm_phys_is_ram(start) && process_keep(running_proc(), address, start, size);
	const u32 flags = MR_WRITE | MR_NEW | (combining ? MR_COMBINING : 0);
	for(size_t i = 0; i < size; i += PAGE_SIZE){
		bool ok = region_map(running_proc()->address_space, address + i, start + i, flags);
		assert(ok); // (the tables are there already)
		if(!keep){
			mm_phys_free(start + i); // (the region keeps it now)
		}
	}
	return address;
}
