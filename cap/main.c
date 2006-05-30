//              ---- main.c ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

bool cap_init(void){
	return true;
}

// Free the caps of a table from 'first' on, each one linked to the next
static void init_free_caps(cap_table_t *t, u32 first){
	for(u32 i = first; i < t->size; i++){
		t->table[i].info.free.next.id = 0;
		t->table[i].info.free.next.split.index = i + 1;
		t->table[i].k_ref_count = 0;
		t->table[i].k_write_count = 0;
		t->table[i].kernel.type = free_cap_t;
		t->table[i].id.id = 0;
		t->table[i].id.split.index = i;
	}
	t->table[t->size - 1].info.free.next.split.version = 0xFFF; // the last one
	t->first_free_cap.id = 0;
	t->first_free_cap.split.index = first;
}

// Make a table (or a new one, with no caps) a page bigger
static bool cap_expand_table(cap_table_t *t){
	cap_t *old = t->table;
	u32 pages = (t->size * sizeof(cap_t) + PAGE_SIZE - 1) / PAGE_SIZE;
	cap_t *bigger = (cap_t *)mm_valloc((pages + 1) * PAGE_SIZE);
	if(bigger == NULL){
		return false;
	}
	for(u32 i = 0; i < pages; i++){
		map_page((pointer)bigger + PAGE_SIZE * i, PAGE_MASK & paddr_page((pointer)old + PAGE_SIZE * i), WRITABLE | PRESENT);
		unmap_page((pointer)old + PAGE_SIZE * i);
	}
	// (mm_valloc's memory can't be freed yet)
	u32 used = t->size;
	t->table = bigger;
	t->size = (pages + 1) * PAGE_SIZE / sizeof(cap_t);
	init_free_caps(t, used);
	return true;
}

cap_table_t *cap_create_table(void){
	cap_table_t *t = (cap_table_t *)mm_malloc(sizeof(cap_table_t));
	if(t == NULL){
		return NULL;
	}
	t->table = NULL;
	t->size = 0;
	if(!cap_expand_table(t)){
		mm_free((pointer)t);
		return NULL;
	}
	return t;
}

cap_t *cap_create_p(process_t *p, enum cap_type type){
	if(p == NULL){
		return NULL;
	}
	cap_table_t *t = p->caps;
	if(t->first_free_cap.split.version == 0xFFF){
		// need to allocate some more caps, a page outta do
		if(!cap_expand_table(t)){
			return NULL;
		}
	}
	cap_t *c = &t->table[t->first_free_cap.split.index];
	t->first_free_cap.id = c->info.free.next.id;
	c->kernel.type = type;
	c->id.split.version++;
	return c;
}

cap_t *cap_create(enum cap_type type){
	if(running_thread() == NULL){
		return NULL;
	}
	return cap_create_p(running_proc(), type);
}

bool cap_delete(process_t *p, cap_id cap){
	cap_table_t *t = p->caps;
	if(cap.split.index >= t->size){
		return false;
	}
	cap_t *c = &t->table[cap.split.index];
	if(c->id.id != cap.id || c->kernel.type == free_cap_t || c->kernel.type == dead_cap_t){
		return false;
	}
	if(c->id.split.version >= 0xFFE){
		// its versions are used up: someone could still have an old id
		c->kernel.type = dead_cap_t;
		return true;
	}
	c->kernel.type = free_cap_t;
	c->info.free.next = t->first_free_cap;
	t->first_free_cap.id = 0;
	t->first_free_cap.split.index = cap.split.index;
	return true;
}

bool cap_create_us(cap_id cap, pointer caps){
	(void)cap;
	(void)caps;
	return false; // (not written yet)
}

cap_id cap_move(cap_id cap_donate, cap_id cap_to){
	(void)cap_donate;
	(void)cap_to;
	return (cap_id){ 0 }; // (not written yet)
}

bool cap_destroy(cap_id cap){
	return cap_delete(running_proc(), cap);
}
