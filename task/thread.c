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

// Which of our threads is that cap for ? (NULL if it isn't one)
static thread_t *find_thread(cap_id cap){
	thread_t *t = NULL;
	lock_grab(&running_proc()->caps->l);
	cap_t *c = cap_find(running_proc(), cap);
	if(c == NULL || c->kernel.type != thread_cap_t){
		debug_printf("CAP IS WRONG TYPE or VERSION\n");
	}else{
		t = c->info.thread;
	}
	lock_release(&running_proc()->caps->l);
	return t;
}

bool thread_pause(cap_id cap){
	thread_t *t = find_thread(cap);
	if(t == NULL) return false; // this isnt a valid cap for this op
	t->paused = true;
	// also need to unschedule it
	debug_printf("NOT FINISHED, THREAD (0x%x) NOT ACTUALLY PAUSED\n", cap.id);
	return false;
}

bool thread_resume(cap_id cap){
	thread_t *t = find_thread(cap);
	if(t == NULL) return false; // this isnt a valid cap for this op
	t->paused = false;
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
