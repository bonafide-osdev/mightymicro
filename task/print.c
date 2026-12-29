//              ---- print.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

// What the threads are doing, for debugging

#include "bfos-all.h"

void print_process(process_t *process){
	if(process == NULL){
		printf("NULL process\n");
	}else if(process->description[0] != '\0'){
		printf("%s\n", process->description);
	}else{
		printf("process at 0x%p\n", (void *)process);
	}
}

void print_processes(void){
	lock_grab(&system.process_l);
	for(process_t *p = system.process; p != NULL; p = p->next){
		size_t used = vus_used(p), there = region_used(p->address_space);
		lock_grab(&print_lock);
		printf("%zu KB of memory, %zu KB of it used: ", used / 1024, there / 1024);
		print_process(p);
		lock_release(&print_lock);
	}
	lock_release(&system.process_l);
}

void print_thread(thread_t *thread){
	if(thread == NULL){
		printf("NULL thread\n");
		return;
	}
	printf("thread at 0x%p, PC = 0x%lx, SP = 0x%lx, part of ", (void *)thread, arch_thread_pc(thread), arch_thread_sp(thread));
	print_process(thread->process);
}

static void print_queue_entry(queue_entry_t * entry)
{
	if (!entry) return;
	printf("Priority %u:%u: ", entry->priority.fields.priority, entry->priority.fields.id);
	print_thread((thread_t *)entry);
	print_queue_entry(entry->left);
	print_queue_entry(entry->right);
}

void print_queue(queue_t * queue)
{
	lock_queues();
	check_queue(queue);
	if (queue->heap)
		print_queue_entry(queue->heap);
	else
		printf("(empty)\n");
	unlock_queues();
}

void print_scheduling(void)
{
	lock_queues();
	lock_grab(&print_lock);
	for (size_t i = 0; i < system.cpu_c; i++) {
		printf("CPU%zu is running ", i);
		print_thread(system.cpu[i]->running);
		printf("These threads are waiting to run on it:\n");
		print_queue(&system.cpu[i]->runnable_queue);
	}
	printf("These threads are sleeping:\n");
	print_queue(&sleep_queue);
	lock_release(&print_lock);
	unlock_queues();
}
