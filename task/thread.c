//              ---- thread.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

static thread_t *thread_create_common(process_t *p, pointer start, pointer stack, size_t size,
	bool (*create)(thread_t *, pointer, pointer, size_t, pointer), pointer user_stack){
	thread_t *t = (thread_t *)mm_malloc(sizeof(thread_t));
	if(t == NULL) return NULL;

	t->empty = false;
	t->paused = false;
	t->process = p;
	t->stack = stack;
	t->data = 0;
	t->id.id = 0;
	t->times_scheduled = 0; // not yet run
	t->affinity = &my_cpu->runnable_queue;
	t->exit_queue = t->affinity;
	t->entry.left = NULL;
	t->entry.right = NULL;
	t->entry.parent = NULL;
	t->entry.queue = NULL;
	t->entry.null_path_length = 1;
	t->entry.priority.scalar = 0;

	if(!create(t, start, stack, size, user_stack)){
		mm_free((pointer)t);
		return NULL;
	}

	lock_grab(&system.process_l);
	if(p->dead){
		lock_release(&system.process_l);
		mm_free((pointer)t);
		return NULL;
	}
	process_use(p);
	t->next = p->thread;
	t->prev = NULL;
	if(t->next) t->next->prev = t;
	p->thread = t;
	lock_release(&system.process_l);
	return t;
}

thread_t *kernel_thread_create(process_t *p, void (*start)(thread_t *), pointer stack, size_t size){
	return thread_create_common(p, (pointer)start, stack, size, arch_kernel_thread_create, 0);
}

thread_t *user_thread_create(process_t *p, pointer start, pointer stack, size_t size, pointer user_stack){
	return thread_create_common(p, start, stack, size, arch_user_thread_create, user_stack);
}

// (it has a stack for when it's in the kernel)
cap_id program_thread_create(process_t *p, pointer start, pointer stack){
	cap_id cap = cap_create_empty(p, thread_cap_t);
	if(cap.id == 0){
		return cap;
	}
	pointer kernel_stack = mm_valloc(STACK_SIZE);
	thread_t *t = (kernel_stack == 0) ? NULL : user_thread_create(p, start, kernel_stack, STACK_SIZE, stack);
	if(t == NULL){
		if(kernel_stack != 0) mm_free(kernel_stack);
		cap_delete(p, cap);
		return (cap_id){ 0 };
	}
	t->id = cap;
	cap_fill(p, cap, t);
	reschedule_thread(t);
	return cap;
}

void thread_destroy(thread_t *t){
	process_t *p = t->process;
	cap_delete_thread(p, t);
	lock_grab(&system.process_l);
	if(t->next) t->next->prev = t->prev;
	if(t->prev){
		t->prev->next = t->next;
	}else{
		p->thread = t->next;
	}
	p->dead = (p->thread == NULL);
	lock_release(&system.process_l);
	mm_free(t->stack);
	mm_free((pointer)t);
	if(p->dead){
		process_end(p);
	}
	process_unuse(p);
}

// Set whether one of our threads is paused. false if the cap isn't for one
static bool set_paused(cap_id cap, bool paused){
	process_t *p = running_proc();
	lock_grab(&p->caps->l);
	cap_t *c = cap_find(p, cap);
	bool ok = (c != NULL && c->kernel.type == thread_cap_t && c->info.thread != NULL);
	if(ok){
		c->info.thread->paused = paused;
	}else{
		debug_printf("CAP IS WRONG TYPE or VERSION\n");
	}
	lock_release(&p->caps->l);
	return ok;
}

bool thread_pause(cap_id cap){
	if(!set_paused(cap, true)) return false; // this isnt a valid cap for this op
	// also need to unschedule it
	debug_printf("NOT FINISHED, THREAD (0x%x) NOT ACTUALLY PAUSED\n", cap.id);
	return false;
}

bool thread_resume(cap_id cap){
	if(!set_paused(cap, false)) return false; // this isnt a valid cap for this op
	// also need to re-schedule it
	debug_printf("NOT FINISHED, THREAD (0x%x) NOT ACTUALLY RESUMED\n", cap.id);
	return false;
}

bool thread_sleep(pointer msec){
	sleep_until(get_time() + (msec + 9) / 10);
	return true;
}

void thread_delete_self(void){
	wait_on(&finished_queue);
}

bool thread_delete(cap_id cap){
	debug_printf("NOT IMPLEMENTED (0x%x still exists)\n", cap.id);
	return false;
}
