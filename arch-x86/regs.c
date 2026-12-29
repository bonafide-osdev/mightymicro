//              ---- regs.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

pointer stack_pc(const arch_stack_t *stack){
	return stack->eip;
}

void stack_syscall(arch_stack_t *stack, u32 id){
	stack->eax = syscall_do(id, stack->eax, stack->esi, stack->ecx, stack->edx, stack->edi);
}

void do_debug_printf(const arch_stack_t *stack){
	// (the processor only pushes esp and ss when it was a program's)
	bool program = (stack->cs & 3) != 0;
	debug_printf("CPU%i:\nss = 0x%x\teflags = 0x%x\n"
	"error = 0x%x\tinterrupt = 0x%x\n"
	"eax = 0x%x\tebx = 0x%x\necx = 0x%x\tedx = 0x%x\n"
	"esp = 0x%lx\tebp = 0x%x\nesi = 0x%x\tedi = 0x%x\n"
	"cs = 0x%x\teip = 0x%x (0x%lx)\n"
	"cr2 = 0x%lx\tcr3 = 0x%lx\n",
	(int)my_cpu_id,
	program ? stack->ss : 0x10,
	stack->eflags,
	stack->error,
	stack->interrupt,
	stack->eax,
	stack->ebx,
	stack->ecx,
	stack->edx,
	program ? (pointer)stack->esp : (pointer)&stack->esp,
	stack->ebp,
	stack->esi,
	stack->edi,
	stack->cs,
	stack->eip,
	paging_phys_addr(stack->eip),
	read_cr2(),
	read_cr3()
	);
	if(!program){
		size_t offset;
		const char *name = ksyms_getsym(stack->eip, &offset);
		debug_printf("in <%s+0x%x>, from:\n", name, (u32)offset);
		debug_backtrace(stack->ebp);
	}
}
