//              ---- queue.c ----
// this source code (making up part the NPM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

static thread_t *thread_q[finished_never + 1];
static thread_t *sleep_q;

bool queues_init(void){
	int i;
	for(i = 0; i <= finished_never; i++){
		thread_q[i] = NULL;
	}
	sleep_q = NULL;
	return true;
}

bool enqueue_thread(thread_t *t, enum proc_priority pir){
	thread_t *n = thread_q[pir];
	if(n == NULL){
		thread_q[pir] = t;
		t->next = NULL;
		t->prev = NULL;
	}else{
		while(n->next != NULL) n = n->next;
		n->next = t;
		t->prev = n;
		t->next = NULL;
	}
	return true;
}

thread_t *find_runnable(void){
	int i = 0;
	thread_t *t;
	while(i <= finished_never && thread_q[i] == NULL) i++;
	if(i > finished_never){
		debug_printf("NONE, nothing is runnable\n");
		return NULL;
	}else{
		t = thread_q[i];
		thread_q[i] = thread_q[i]->next;
		if (thread_q[i]) thread_q[i]->prev = NULL;
	}
	return t;
}

void queue_remove_thread(thread_t *t){
	int i;
	if(t->prev != NULL){
		t->prev->next = t->next;
	}else{
		// It's the first of its queue, if it's on one
		for(i = 0; i <= finished_never && thread_q[i] != t; i++) ;
		if(i > finished_never) return;
		thread_q[i] = t->next;
	}
	if(t->next != NULL) t->next->prev = t->prev;
	t->next = NULL;
	t->prev = NULL;
}

void sched_tick(void){ // one tick goes by
	// Wake up any sleeping threads which need waking up.
	// We do this by picking threads off the sleep_q,
	// and either waking them or leaving them on the sleep_q,
	// until we get to the end. Then sleep_q contains the
	// threads which we didn't wake up.
	
	thread_t * t;
	thread_t * n = NULL;
	if(sleep_q == NULL){
		return;
	}
	if(sleep_q->next == NULL){
		if(sleep_q->sleep_till <= get_time()){
			enqueue_thread(sleep_q, sleep_q->process->priority);
			sleep_q = NULL;
		} // else do nothing
		return;
	}
	while(sleep_q != NULL){
		t = sleep_q;
		sleep_q = sleep_q->next;
		if (t) {
			if (t->sleep_till <= get_time())
				enqueue_thread(t, t->process->priority);
			else{
				t->next = n;
				n = t;
			}
		}
	}
	
	sleep_q = n;
}
