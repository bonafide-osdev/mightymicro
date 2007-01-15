//              ---- tasks.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

bool arch_task_init(void){
	tss_init();
	if(!arch_int_init_mm() || !fpu_init()) return false;
	smp_wait();
	return true;
}

void switch_to_thread(struct thread_s * thread) {
	// We just switch stacks and jump,
	// as these are meant to the kernel-mode part of threads.
	// Returning to user mode is separate.

	static arch_thread_t startup; // (the kernel starting: nothing goes back to it)
	arch_thread_t *from = running_thread() ? &running_thread()->arch : &startup;
	arch_thread_t *to = &thread->arch;
	fpu_save();
	running_thread() = thread;
	tss_set_stack(to->ring0_esp);
	fpu_restore();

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

bool arch_kernel_thread_create(struct thread_s * thread, pointer start,
	pointer stack, size_t size, pointer user_stack)
{
	(void)user_stack;
	u32 * stack_top = (u32 *)(stack + size);
	stack_top[-1] = (u32)thread;
	stack_top[-2] = start;
	thread->arch.fpuser = false;
	thread->arch.program = false;
	thread->arch.saved_eip = (u32)kernel_thread_entry;
	thread->arch.saved_esp = (u32)(stack_top - 2);
	thread->arch.ring0_esp = (u32)stack_top;
	return true;
}

bool arch_user_thread_create(struct thread_s * thread, pointer start,
	pointer stack, size_t size, pointer user_stack)
{
	u32 * stack_top = (u32 *)(stack + size);
	// (what iret takes)
	stack_top[-1] = 0x23; // ss
	stack_top[-2] = user_stack; // esp
	stack_top[-3] = 0x3202; // eflags: interrupts are on, and it can use the I/O ports
	stack_top[-4] = 0x1B; // cs
	stack_top[-5] = start;
	thread->arch.fpuser = false;
	thread->arch.program = true;
	thread->arch.saved_eip = (u32)user_thread_entry;
	thread->arch.saved_esp = (u32)(stack_top - 5);
	thread->arch.ring0_esp = (u32)stack_top;
	return true;
}

// (what the processor pushed at the top of the kernel's stack when it left the program:
// eip, cs, eflags, esp and ss)
static const u32 *program_state(thread_t *thread){
	const u32 *state = (const u32 *)thread->arch.ring0_esp - 5;
	return thread->arch.program ? state : NULL;
}

pointer arch_thread_pc(thread_t *thread){
	const u32 *state = program_state(thread);
	return state ? state[0] : thread->arch.saved_eip;
}

pointer arch_thread_sp(thread_t *thread){
	const u32 *state = program_state(thread);
	return state ? state[3] : thread->arch.saved_esp;
}

// (before arch_start_cpus)
void arch_no_threads(void){
	debug_printf("No threads left to run\n");
	halt();
}
