//              ---- tasks.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

bool arch_task_init(void){
	tss_init();
#ifdef OUT_SCREEN
	if(!screen_init()){
		debug_printf("the debug output can't have the screen\n");
	}
#endif
	if(!arch_int_init_mm() || !fpu_init()) return false;
	paging_init_cpu();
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
	tss_set_stack(to->ring0_sp);
	fpu_restore();

	// (they're all changed by the time it comes back here)
#ifdef ARCH_AMD64
	__asm__ volatile(
		"pushq %%rbp\n"
		"leaq 1f(%%rip), %%rcx\n"
		"movq %%rcx, %c[pc](%0)\n"
		"movq %%rsp, %c[sp](%0)\n"
		"movq %c[sp](%1), %%rsp\n"
		"jmpq *%c[pc](%1)\n"
	"1:\n"
		"popq %%rbp\n"
		: "+a"(from), "+d"(to)
		: [sp]"i"(__builtin_offsetof(arch_thread_t, saved_sp)),
		  [pc]"i"(__builtin_offsetof(arch_thread_t, saved_pc))
		: "rbx", "rcx", "rsi", "rdi", "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15", "cc", "memory");
#else
	__asm__ volatile(
		"pushl %%ebp\n"
		"movl %%esp, %c[sp](%0)\n"
		"movl $1f, %c[pc](%0)\n"
		"movl %c[sp](%1), %%esp\n"
		"jmpl *%c[pc](%1)\n"
	"1:\n"
		"popl %%ebp\n"
		: "+a"(from), "+d"(to)
		: [sp]"i"(__builtin_offsetof(arch_thread_t, saved_sp)),
		  [pc]"i"(__builtin_offsetof(arch_thread_t, saved_pc))
		: "ebx", "ecx", "esi", "edi", "cc", "memory");
#endif
}

bool arch_kernel_thread_create(struct thread_s * thread, pointer start,
	pointer stack, size_t size, pointer user_stack)
{
	(void)user_stack;
	pointer * stack_top = (pointer *)(stack + size);
	stack_top[-1] = (pointer)thread;
	stack_top[-2] = start;
	thread->arch.fpuser = false;
	thread->arch.program = false;
	thread->arch.saved_pc = (pointer)kernel_thread_entry;
	thread->arch.saved_sp = (pointer)(stack_top - 2);
	thread->arch.ring0_sp = (pointer)stack_top;
	return true;
}

bool arch_user_thread_create(struct thread_s * thread, pointer start,
	pointer stack, size_t size, pointer user_stack)
{
	pointer * stack_top = (pointer *)(stack + size);
	// (what iret takes: on AMD64 its stack's aligned to 16 bytes here)
	stack_top[-1] = 0x23; // ss
	stack_top[-2] = user_stack; // sp
	// flags: interrupts are on, and 0x3000 lets it use the I/O ports (and turn interrupts off)
	stack_top[-3] = 0x202 | ((thread->process->rights & right_hardware) ? 0x3000 : 0);
	stack_top[-4] = 0x1B; // cs
	stack_top[-5] = start;
	thread->arch.fpuser = false;
	thread->arch.program = true;
	thread->arch.saved_pc = (pointer)user_thread_entry;
	thread->arch.saved_sp = (pointer)(stack_top - 5);
	thread->arch.ring0_sp = (pointer)stack_top;
	return true;
}

// (what the processor pushed at the top of the kernel's stack when it left the program:
// pc, cs, flags, sp and ss)
static const pointer *program_state(thread_t *thread){
	const pointer *state = (const pointer *)thread->arch.ring0_sp - 5;
	return thread->arch.program ? state : NULL;
}

pointer arch_thread_pc(thread_t *thread){
	const pointer *state = program_state(thread);
	return state ? state[0] : thread->arch.saved_pc;
}

pointer arch_thread_sp(thread_t *thread){
	const pointer *state = program_state(thread);
	return state ? state[3] : thread->arch.saved_sp;
}

// (before arch_start_cpus)
void arch_no_threads(void){
	debug_printf("No threads left to run\n");
	halt();
}
