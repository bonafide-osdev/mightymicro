//              ---- tasks.c ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

static u32 kstack1[1024], kstack2[1024];
pointer * next_kstack = &kstack1[1023]; // (start.s starts on this)

// The kernel's running on that one now: interrupts need another
void kstack_started(void){
	next_kstack = &kstack2[1023];
}

bool arch_task_init(void){
	return arch_int_init_mm();
}

void switch_to_thread(struct thread_s * thread) {
	// We just switch stacks and jump,
	// as these are meant to the kernel-mode part of threads.
	// Returning to user mode is separate.

	static arch_thread_t startup; // (the kernel starting: nothing goes back to it)
	arch_thread_t *from = running_thread() ? &running_thread()->arch : &startup;
	arch_thread_t *to = &thread->arch;
	running_thread() = thread;

	// (they're all changed by the time it comes back here)
	__asm__ volatile(
		"pushl %%ebp\n"
		"movl %%esp, %c[esp](%0)\n"
		"movl $1f, %c[eip](%0)\n"
		"movl %c[esp](%1), %%esp\n"
		"jmpl *%c[eip](%1)\n"
	"1:\n"
		"popl %%ebp\n"
		: "+a"(from), "+d"(to)
		: [esp]"i"(__builtin_offsetof(arch_thread_t, saved_esp)),
		  [eip]"i"(__builtin_offsetof(arch_thread_t, saved_eip))
		: "ebx", "ecx", "esi", "edi", "cc", "memory");
}

bool arch_thread_create(struct thread_s * thread, void (*start)(struct thread_s *),
	pointer stack, size_t size)
{
	u32 * stack_top = (u32 *)(stack + size);
	stack_top[-1] = (u32)thread;
	stack_top[-2] = (u32)start;
	thread->arch.saved_eip = (u32)kernel_thread_entry;
	thread->arch.saved_esp = (u32)(stack_top - 2);
	return true;
}

void arch_no_threads(void){
	debug_printf("No threads left to run\n");
	halt();
}
