//              ---- main.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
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
		paging_map((pointer)bigger + PAGE_SIZE * i, paging_phys_addr((pointer)old + PAGE_SIZE * i), WRITABLE | PRESENT);
		paging_unmap((pointer)old + PAGE_SIZE * i);
	}
	if(old != NULL){
		mm_free((pointer)old);
	}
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
	lock_init(&t->l);
	t->table = NULL;
	t->size = 0;
	t->dropped = NULL;
	if(!cap_expand_table(t)){
		mm_free((pointer)t);
		return NULL;
	}
	return t;
}

static void lock_caps(process_t *p){
	lock_grab(&p->caps->l);
}

static void unlock_caps(process_t *p){
	lock_release(&p->caps->l);
}

// Lock two processes' caps (which can be the same one). Always in the same
// order, so that two of these can't wait for each other
static void lock_both_caps(process_t *a, process_t *b){
	lock_caps((pointer)a < (pointer)b ? a : b);
	if(a != b) lock_caps((pointer)a < (pointer)b ? b : a);
}

static void unlock_both_caps(process_t *a, process_t *b){
	unlock_caps(a);
	if(a != b) unlock_caps(b);
}

// (with the table locked, as for all of the static functions here)
static cap_t *take_cap(process_t *p, enum cap_type type){
	cap_table_t *t = p->caps;
	if(p->dead){ // (its caps have been closed, or are about to be)
		return NULL;
	}
	if(t->first_free_cap.split.version == 0xFFF){
		// need to allocate some more caps, a page outta do
		if(!cap_expand_table(t)){
			return NULL;
		}
	}
	cap_t *c = &t->table[t->first_free_cap.split.index];
	t->first_free_cap.id = c->info.free.next.id;
	c->kernel.type = type;
	c->info.process = NULL;
	c->told = false;
	c->id.split.version++;
	return c;
}

cap_t *cap_create_p(process_t *p, enum cap_type type){
	if(p == NULL){
		return NULL;
	}
	lock_caps(p);
	cap_t *c = take_cap(p, type);
	unlock_caps(p);
	return c;
}

cap_t *cap_create(enum cap_type type){
	if(running_thread() == NULL){
		return NULL;
	}
	return cap_create_p(running_proc(), type);
}

cap_t *cap_find(process_t *p, cap_id cap){
	if(cap.split.index >= p->caps->size){
		return NULL;
	}
	cap_t *c = &p->caps->table[cap.split.index];
	if(c->id.id != cap.id || c->kernel.type == free_cap_t || c->kernel.type == dead_cap_t){
		return NULL;
	}
	return c;
}

static bool put_cap(process_t *p, cap_id cap){
	cap_table_t *t = p->caps;
	cap_t *c = cap_find(p, cap);
	if(c == NULL){
		return false;
	}
	if(c->kernel.type == ipc_cap_t && c->info.ico != NULL){
		ipc_mesg_t *im = ipc_object_close(c->info.ico, ipc_object_end(c->info.ico, p, cap));
		if(im != NULL){
			ipc_mesg_t *last = im;
			while(last->next != NULL){
				last = last->next;
			}
			last->next = t->dropped;
			t->dropped = im;
		}
	}
	if(c->kernel.type == ipmm_cap_t && c->info.imo != NULL){
		ipmm_object_close(c->info.imo, p, cap);
	}
	if(c->kernel.type == process_cap_t && c->info.process != NULL){
		process_unuse(c->info.process);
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

bool cap_delete(process_t *p, cap_id cap){
	lock_caps(p);
	bool deleted = put_cap(p, cap);
	ipc_wake(p); // (a thread could be waiting for it)
	// The messages that were waiting for it can have caps too, and nobody will
	// know their ids now. (Each one can add more messages)
	while(p->caps->dropped != NULL){
		ipc_mesg_t *im = p->caps->dropped;
		p->caps->dropped = im->next;
		for(size_t i = im->cdone; i < im->clen; i++){
			put_cap(p, im->caps[i]);
		}
		mm_free((pointer)im);
	}
	unlock_caps(p);
	return deleted;
}

void cap_delete_all(process_t *p){
	for(u32 i = 0; i < p->caps->size; i++){ // (it doesn't get any more, so it isn't moved)
		cap_delete(p, p->caps->table[i].id);
	}
}

void cap_delete_thread(process_t *p, thread_t *t){
	lock_caps(p);
	for(u32 i = 0; i < p->caps->size; i++){
		cap_t *c = &p->caps->table[i];
		if(c->kernel.type == thread_cap_t && c->info.thread == t){
			put_cap(p, c->id);
		}
	}
	unlock_caps(p);
}

// The process that a cap can give things to (its own, or an ipc cap's other end).
// process_release it
static process_t *get_other_process(process_t *p, cap_id cap){
	cap_t *c = cap_find(p, cap);
	if(c == NULL){
		return NULL;
	}
	process_t *other = NULL;
	switch(c->kernel.type){
		case process_cap_t:
			other = c->info.process;
			if(other != NULL) process_grab(other);
			return other;
		case ipc_cap_t:
			// (NULL if it's gone)
			lock_grab(&c->info.ico->lock);
			other = c->info.ico->proc[!ipc_object_end(c->info.ico, p, cap)];
			if(other != NULL) process_grab(other); // (not after this, as it could close its end)
			lock_release(&c->info.ico->lock);
			return other;
		default:
			debug_printf("TYPE NOT IMPLEMENTED (%i,0x%x)\n", c->kernel.type, cap.id);
			return NULL;
	}
}

bool cap_create_us(cap_id cap, pointer caps, enum cap_type type, size_t size){
	// tests we need
	//	check that caps is actualy in user space, and that it wont do anything funky
	if(type != ipc_cap_t && type != ipmm_cap_t){
		debug_printf("Cannot create cap of this type\n");
		return false;
	}
	process_t *me = running_proc();
	lock_caps(me);
	process_t *proc[2] = { me, NULL };
	if(cap.id != 0){
		proc[1] = get_other_process(me, cap);
	}else{ // both ends are for us
		proc[1] = me;
		process_grab(me);
	}
	unlock_caps(me);
	if(proc[1] == NULL){
		return false;
	}
	cap_id ids[2];
	void *object = NULL;
	int made;
	lock_both_caps(proc[0], proc[1]);
	for(made = 0; made < 2; made++){
		cap_t *c = take_cap(proc[made], type);
		if(c == NULL){
			break;
		}
		c->info.ico = NULL;
		ids[made] = c->id;
	}
	if(made == 2){
		if(type == ipc_cap_t){
			object = ipc_object_create(ids, proc);
		}else{
			object = ipmm_object_create(ids, proc, size);
		}
	}
	// (not until now, as making a cap can move the table)
	for(int i = 0; i < made; i++){
		if(object == NULL){
			put_cap(proc[i], ids[i]);
		}else if(type == ipc_cap_t){
			cap_find(proc[i], ids[i])->info.ico = object;
		}else{
			cap_find(proc[i], ids[i])->info.imo = object;
		}
	}
	unlock_both_caps(proc[0], proc[1]);
	process_release(proc[1]);
	if(object == NULL){
		return false;
	}
	((cap_id *)caps)[0] = ids[0];
	((cap_id *)caps)[1] = ids[1];
	return true;
}

cap_id cap_move(cap_id cap_donate, cap_id cap_to){
	process_t *me = running_proc();
	cap_id new_id = { 0 };
	lock_caps(me);
	process_t *to = get_other_process(me, cap_to);
	unlock_caps(me);
	if(to == NULL){
		return new_id;
	}
	lock_both_caps(me, to);
	cap_t *don = cap_find(me, cap_donate);
	if(don == NULL || (don->kernel.type != process_cap_t && don->kernel.type != ipc_cap_t)){
		if(don != NULL) debug_printf("cap_move: CANT MOVE TYPE %i yet\n", don->kernel.type);
		unlock_both_caps(me, to);
		process_release(to);
		return new_id;
	}
	if(don->kernel.type == ipc_cap_t && ipc_object_has_caps(don->info.ico, ipc_object_end(don->info.ico, me, cap_donate))){
		// they're ours, so whoever gets it couldn't use them
		debug_printf("cap_move: receive the caps waiting for it first\n");
		unlock_both_caps(me, to);
		process_release(to);
		return new_id;
	}
	cap_t moving = *don; // (a copy, as take_cap can move the table)
	cap_t *new = take_cap(to, moving.kernel.type);
	bool moved = (new != NULL && moving.kernel.type == ipc_cap_t);
	if(new != NULL){
		new_id = new->id;
		new->info = moving.info;
		if(moving.kernel.type == ipc_cap_t){
			// it's still the same end, with what's waiting for it
			ipc_cap_object_t *ico = moving.info.ico;
			lock_grab(&ico->lock);
			int side = ipc_object_end(ico, me, cap_donate);
			ico->proc[side] = to;
			ico->cap[side] = new_id;
			lock_release(&ico->lock);
		}
		cap_find(me, cap_donate)->info.process = NULL; // (so it isn't closed)
		put_cap(me, cap_donate);
	}
	unlock_both_caps(me, to);
	if(moved){ // whoever's waiting for it can't get anything now, and there can be messages for 'to'
		ipc_wake(me);
		ipc_wake(to);
	}
	process_release(to);
	return new_id;
}

bool cap_destroy(cap_id cap){
	if(running_thread() == NULL){
		return false;
	}
	return cap_delete(running_proc(), cap);
}

cap_id cap_create_empty(process_t *p, enum cap_type type){
	cap_id id = { 0 };
	lock_caps(p);
	cap_t *c = take_cap(p, type);
	if(c != NULL){
		c->info.process = NULL;
		id = c->id;
	}
	unlock_caps(p);
	return id;
}

void cap_fill(process_t *p, cap_id cap, void *object){
	lock_caps(p);
	cap_t *c = cap_find(p, cap);
	if(c != NULL){ // (another thread can have destroyed it)
		if(c->kernel.type == thread_cap_t){
			c->info.thread = object;
		}else{
			c->info.process = object;
			process_use(object);
		}
	}
	unlock_caps(p);
}

process_t *cap_find_process(cap_id cap){
	process_t *me = running_proc();
	process_t *p = NULL;
	lock_caps(me);
	cap_t *c = cap_find(me, cap);
	if(c != NULL && c->kernel.type == process_cap_t){
		p = c->info.process;
		if(p != NULL) process_use(p);
	}
	unlock_caps(me);
	return p;
}
