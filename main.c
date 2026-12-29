//              ---- main.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

#define TEST_THREADS 10

static process_t *test_procs[2];
// Every thread sends two messages to the other process, and each cap is answered
static atomic_t to_receive[2] = { TEST_THREADS / 2 * 3, TEST_THREADS / 2 * 3 };

static void thread(thread_t * t){
	atomic_t *left = &to_receive[t->process == test_procs[1]];
	cap_id my_caps[2];
	// Its process's first cap is for the other process
	cap_id other;
	other.split.index = 0;
	other.split.version = 1;
	if(!cap_create_us(other, (pointer)my_caps, ipc_cap_t, 0)){
		debug_printf("cap_create_us FAILED\n");
	}
	debug_printf("In thread %p, caps are 0x%x and 0x%x\n", (void *)t, my_caps[0].id, my_caps[1].id);
	// Say which cap it comes from (they are the same in both processes)
	char data[3] = { (char)('a' + my_caps[0].split.index), (char)('b' + my_caps[1].split.index), '\0' };
	if(!ipc_reply(my_caps[0], (pointer)data, sizeof(data), NULL, 0)){
		debug_printf("ipc_reply FAILED\n");
	}
	// And one with a cap, for the other process to answer with
	cap_id gift[2];
	if(!cap_create_us(other, (pointer)gift, ipc_cap_t, 0) || !ipc_reply(my_caps[0], (pointer)"cap", 4, &gift[0], 1)){
		debug_printf("sending a cap FAILED\n");
	}
	// Whatever any of the other process's threads sent
	cap_id cap = { 0 };
	char mesg[4];
	cap_id got;
	while(atomic_read(left) > 0){
		yield();
		if(ipc_recv(&cap, (pointer)mesg, sizeof(mesg), &got, 1, false) == 0){
			continue; // (one that's still coming, or that another thread's got)
		}
		atomic_dec(left);
		if(got.id == 0){
			debug_printf("ipc_recv on 0x%x got '%s'\n", cap.id, mesg);
		}else{
			bool sent = ipc_reply(got, (pointer)"ok", 3, NULL, 0);
			debug_printf("ipc_recv on 0x%x got '%s' and 0x%x, which %s\n", cap.id, mesg, got.id, (sent && cap_destroy(got)) ? "works" : "FAILED");
		}
		cap.id = 0;
	}
}

// Give a process a cap for another
static bool give_process(process_t * p, process_t * other){
	cap_t * c = cap_create_p(p, process_cap_t);
	if(c == NULL) return false;
	process_use(other);
	c->info.process = other;
	return true;
}

// Two processes that send messages to each other
static bool start_tests(void){
	process_t * p1 = process_create("test process 1");
	process_t * p2 = process_create("test process 2");
	if(p1 == NULL || p2 == NULL || !give_process(p1, p2) || !give_process(p2, p1)){
		debug_printf("couldn't make two processes\n");
		return false;
	}
	test_procs[0] = p1;
	test_procs[1] = p2;
	for(int i = 0; i < TEST_THREADS; i++){
		pointer stack = mm_valloc(STACK_SIZE);
		thread_t * t = (stack == 0) ? NULL : kernel_thread_create((i & 1) ? p2 : p1, thread, stack, STACK_SIZE);
		if(t == NULL){
			debug_printf("couldn't make thread %i\n", i);
			return false;
		}
		reschedule_thread(t);
	}
	process_unuse(p1); // (their threads keep them)
	process_unuse(p2);
	return true;
}

int main(void){
	debug_printf("MM (mighty micro), a kernel for BFOS\nStarting up\n");
	debug_printf("Starting system ... ");
	if(!system_init()){
		debug_printf("FAILED\n");
		return -1;
	}
	debug_printf("OK\n");
	debug_printf("Starting MM ... ");
	if(!mm_init()){
		debug_printf("FAILED\n");
		return -1;
	}
	debug_printf("OK\n");
	debug_printf("Starting CPU ... ");
	if(!cpu_init()){
		debug_printf("FAILED\n");
		return -1;
	}
	debug_printf("OK\n");
	debug_printf("Starting Tasking ... ");
	if(!task_init()){
		debug_printf("FAILED\n");
		return -1;
	}
	debug_printf("OK\n");
	debug_printf("Starting Caps ... ");
	if(!cap_init()){
		debug_printf("FAILED\n");
		return -1;
	}
	debug_printf("OK\n");
	debug_printf("Starting IP ... ");
	if(!ip_init()){
		debug_printf("FAILED\n");
		return -1;
	}
	debug_printf("OK\n");
	if(!arch_cleanup()){
		debug_printf("couldn't find the modules\n");
		return 1;
	}
	if(!collector_init()){
		debug_printf("couldn't start the collector\n");
		return 1;
	}
	if(have_loader()){
		if(!start_loader()){
			debug_printf("couldn't start the loader\n");
			return 1;
		}
	}else{
		debug_printf("Not loading anything\n");
		if(!start_tests()){
			return 1;
		}
	}
	if(!arch_start_cpus()){
		debug_printf("couldn't start the processors\n");
		return 1;
	}
	lock_queues(); // (the thread unlocks them)
	thread_t * next = pick_thread(&my_cpu->runnable_queue);
	// (the other processors can have taken all of them already)
	switch_to_thread((next != NULL) ? next : my_cpu->idle);
	return 1; // (it doesn't come back here)
}
