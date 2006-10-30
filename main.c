//              ---- main.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

static void thread(thread_t * t){
	cap_id my_caps[2];
	// Its process's first cap is for the other process
	cap_id other;
	other.split.index = 0;
	other.split.version = 1;
	if(!cap_create_us(other, (pointer)my_caps, ipc_cap_t)){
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
	if(!cap_create_us(other, (pointer)gift, ipc_cap_t) || !ipc_reply(my_caps[0], (pointer)"cap", 4, &gift[0], 1)){
		debug_printf("sending a cap FAILED\n");
	}
	yield();
	// Whatever any of the other process's threads sent
	cap_id cap = { 0 };
	char mesg[4];
	cap_id got;
	while(ipc_recv(&cap, (pointer)mesg, sizeof(mesg), &got, 1, false) != 0){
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
	c->info.process = other;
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
	process_t * p1 = process_create();
	process_t * p2 = process_create();
	if(p1 == NULL || p2 == NULL || !give_process(p1, p2) || !give_process(p2, p1)){
		debug_printf("couldn't make two processes\n");
		return 1;
	}
	for(int i = 0; i < 10; i++){
		pointer stack = mm_valloc(STACK_SIZE);
		thread_t * t = (stack == 0) ? NULL : kernel_thread_create((i & 1) ? p2 : p1, thread, stack, STACK_SIZE);
		if(t == NULL){
			debug_printf("couldn't make thread %i\n", i);
			return 1;
		}
		add_thread(t, &runnable_queue);
	}
	if(!start_loader()){
		debug_printf("couldn't start the loader\n");
		return 1;
	}
	lock_queues(); // (the thread unlocks them)
	switch_to_thread(pick_thread(&runnable_queue));
	return 1; // (it doesn't come back here)
}
