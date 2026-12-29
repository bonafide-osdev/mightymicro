//              ---- process.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

void set_description(process_t *p, const char *description){
	size_t i = 0;
	for(; description != NULL && description[i] != '\0' && i < PROCESS_DESCRIPTION_LENGTH; i++){
		p->description[i] = description[i];
	}
	memset(&p->description[i], 0, sizeof(p->description) - i);
}

// (print_lock's held)
static void print_line(process_t *p){
	for(size_t i = 0; i < p->line_length; i++){
		debug_char(p->line[i]);
	}
	p->line_length = 0;
}

void process_print(process_t *p, char c){
	lock_grab(&print_lock);
	p->line[p->line_length++] = c;
	if(c == '\n' || p->line_length == PROCESS_LINE_LENGTH){
		print_line(p);
	}
	lock_release(&print_lock);
}

process_t *process_create(const char *description){
	process_t *p = (process_t *)mm_malloc(sizeof(process_t));
	if(p == NULL) return NULL;
	p->priority = finished_soon; // my priority
	p->rights = 0;
	p->thread = NULL; // my threads
	size_t map_size = (system.u_virt_stop - system.u_virt_start) / PAGE_SIZE / 8; // (a bit for each page)
	p->vmc_page = mm_valloc(map_size); // setup a virtual memory map
	p->caps = cap_create_table();
	p->address_space = (p->vmc_page == 0 || p->caps == NULL) ? NULL : region_create_address_space();
	if(p->address_space == NULL){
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
	p->device_memory = NULL;
	p->line_length = 0;
	p->ipc_queue.heap = NULL;
	p->ipc_wakes = 0;
	p->users = 1;
	p->refs = 1; // (the users', which the collector releases)
	p->dead = false;
	p->ended = false;
	p->killed = false;
	set_description(p, description);

	lock_grab(&system.process_l);
	p->prev = NULL;
	p->next = system.process;
	if(p->next) p->next->prev = p;
	system.process = p;
	lock_release(&system.process_l);
	return p;
}

void process_use(process_t *p){
	atomic_inc(&p->users);
}

void process_unuse(process_t *p){
	if(atomic_dec(&p->users) == 0){
		collector_add_process(p);
	}
}

void process_grab(process_t *p){
	atomic_inc(&p->refs);
}

void process_release(process_t *p){
	if(atomic_dec(&p->refs) == 0){
		collector_add_process(p);
	}
}

bool process_keep(process_t *p, pointer address, pointer start, size_t size){
	device_memory *d = (device_memory *)mm_malloc(sizeof(device_memory));
	if(d == NULL) return false;
	*d = (device_memory){ .address = address, .start = start, .size = size };
	lock_grab(&p->vmc_lock);
	d->next = p->device_memory;
	p->device_memory = d;
	lock_release(&p->vmc_lock);
	return true;
}

static void free_first(device_memory **from){
	device_memory *d = *from;
	*from = d->next;
	for(size_t i = 0; i < d->size; i += PAGE_SIZE){
		mm_phys_free(d->start + i);
	}
	mm_free((pointer)d);
}

void process_unkeep(process_t *p, pointer address, size_t size){
	for(device_memory **d = &p->device_memory; *d != NULL; d = &(*d)->next){
		if((*d)->address == address && (*d)->size == size){
			free_first(d);
			return;
		}
	}
}

void process_end(process_t *p){
	lock_grab(&system.process_l);
	p->dead = true;
	lock_release(&system.process_l);
	cap_delete_all(p); // (whatever was talking to it finds out)
	vus_empty(p);
	ipc_process_ended(p);
	lock_grab(&print_lock);
	print_line(p); // (it might not have finished its last one)
	lock_release(&print_lock);
}

// Is this thread waiting for something, other than its turn ? (The queues are locked)
static bool is_waiting(thread_t *t){
	queue_entry_t *top = &t->entry;
	while(top->parent != NULL) top = top->parent;
	if(top->queue == NULL || top->queue == &finished_queue){
		return false; // (it's running, hasn't started yet, or has ended)
	}
	for(size_t i = 0; i < system.cpu_c; i++){
		if(top->queue == &system.cpu[i]->runnable_queue) return false;
	}
	return true;
}

void process_kill(process_t *p){
	lock_grab(&system.process_l); // (so there can't be more threads)
	lock_queues();
	p->killed = true;
	for(thread_t *t = p->thread; t != NULL; t = t->next){
		t->paused = false;
		if(is_waiting(t)){
			t->parked = false;
			unqueue_thread(t);
			reschedule_thread(t);
		}
	}
	unlock_queues();
	lock_release(&system.process_l);
}

void process_destroy(process_t *p){
	region_free_address_space(p->address_space); // (another process can have mapped something since it ended)
	while(p->device_memory != NULL){ // (nothing looks after a device for it now)
		free_first(&p->device_memory);
	}
	lock_grab(&system.process_l);
	if(p->next) p->next->prev = p->prev;
	if(p->prev){
		p->prev->next = p->next;
	}else{
		system.process = p->next;
	}
	lock_release(&system.process_l);
	mm_free((pointer)p->caps->table);
	mm_free((pointer)p->caps);
	mm_free(p->vmc_page);
	debug_printf("Destroyed process '%s' (%u pages are free)\n", p->description, (unsigned)mm_phys_unused());
	mm_free((pointer)p);
}
