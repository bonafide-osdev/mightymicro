//              ---- main.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)
#include "bfos-all.h"

#include <malloc.h>
#define system libc_system // (ours is a struct)
#include <stdlib.h>
#undef system

bool arch_system_init(void){
	// basically we setup everything that is arch-dependant here
	// that is: 
	// physical memory
	// pointers to user/kernel virtual memory areas
	system.k_virt_start = (pointer)malloc(0x1001000);
	if(system.k_virt_start == (pointer)NULL){
		debug_printf("k_virt_start failed\n");
		return false;
	}
	system.k_virt_start += (PAGE_SIZE - 1);
	system.k_virt_start -= system.k_virt_start % PAGE_SIZE;
	system.k_virt_stop = system.k_virt_start + 0x1000000;
	
	system.u_virt_start = (pointer)malloc(0x10001000);
	if(system.u_virt_start == (pointer)NULL){
		debug_printf("u_virt_start failed\n");
		return false;
	}
	system.u_virt_start += (PAGE_SIZE - 1);
	system.u_virt_start -= system.u_virt_start % PAGE_SIZE;
	system.u_virt_stop = system.u_virt_start + 0x10000000;
	
	// paging on
	// interrupts on
	// smp (if avaliable)
	system.cpu = malloc(sizeof(cpu_t *));
	system.cpu_c = 1;
	system.cpu[0] = malloc(sizeof(cpu_t));
	system.cpu[0]->running = NULL;
	system.cpu[0]->idle = NULL;
	system.cpu[0]->id = 0;
	system.cpu[0]->apic_id = 0;
	system.cpu[0]->runnable_queue.heap = NULL;
	// io controls
	// time
	return true;
}

lock_t print_lock = { MAX_ATOMIC_T, 0 };
__thread cpu_t *my_cpu;
__thread unsigned int my_cpu_id = 0;

bool cpu_init(void){
	my_cpu = system.cpu[0];
	return my_cpu != NULL;
}

bool arch_task_init(void){
	return true;
}

bool arch_cleanup(void){
	system.mods = NULL;
	system.mod_c = 0;
	return true;
}

// Threads are switched with ucontext. (svn used GNU Pth, which isn't kept up)

// (makecontext's arguments are ints: it's running, and its start is on its stack)
static void thread_main(void){
	finish_context_switch();
	pointer start = ((pointer *)(running_thread()->arch.context.uc_stack.ss_sp))[0];
	((void (*)(thread_t *))start)(running_thread());
	thread_delete_self();
}

// Nothing can happen to make one runnable, so it's all over
void arch_no_threads(void){
	debug_printf("No threads left to run\n");
	exit(0);
}

bool arch_kernel_thread_create(thread_t *thread, pointer start, pointer stack, size_t size, pointer user_stack){
	(void)user_stack;
	ucontext_t *context = &thread->arch.context;
	if(getcontext(context) != 0){
		return false;
	}
	context->uc_stack.ss_sp = (void *)stack;
	context->uc_stack.ss_size = size;
	context->uc_link = NULL;
	((pointer *)stack)[0] = start; // (the end that's used last)
	makecontext(context, thread_main, 0);
	return true;
}

// (there's nothing to run programs in)
bool arch_user_thread_create(thread_t *thread, pointer start, pointer stack, size_t size, pointer user_stack){
	(void)thread;
	(void)start;
	(void)stack;
	(void)size;
	(void)user_stack;
	return false;
}

void set_address_space(process_t *process){
	(void)process;
}

#ifdef __LP64__
#define REG_PC REG_RIP
#define REG_SP REG_RSP
#else
#define REG_PC REG_EIP
#define REG_SP REG_ESP
#endif

pointer arch_thread_pc(thread_t *thread){
	return thread->arch.context.uc_mcontext.gregs[REG_PC];
}

pointer arch_thread_sp(thread_t *thread){
	return thread->arch.context.uc_mcontext.gregs[REG_SP];
}

// Returns when something switches back to the thread that called it. (The queues
// are locked)
void switch_to_thread(thread_t *thread){
	thread_t *last = running_thread();
	running_thread() = thread;
	if(last != NULL){
		swapcontext(&last->arch.context, &thread->arch.context);
	}else{
		setcontext(&thread->arch.context); // (the kernel starting)
	}
}

void halt(void){
	debug_printf("Halt\n");
	exit(1);
}

void lock_stuck(lock_t *l){
	debug_printf("STUCK: for the lock @ %p that %u has\n", (void *)l, (unsigned)l->holder);
}
