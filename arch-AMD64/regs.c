//              ---- regs.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

pointer stack_pc(const arch_stack_t *stack){
	return stack->rip;
}

// (they're the same ones as on x86, or what's the bottom half of them there)
void stack_syscall(arch_stack_t *stack, u32 id){
	stack->rax = syscall_do(id, stack->rax, stack->rsi, stack->rcx, stack->rdx, stack->rdi);
}

void do_debug_printf(const arch_stack_t *stack){
	debug_printf("CPU%i:\nss = 0x%lx\trflags = 0x%lx\n"
	"error = 0x%lx\tinterrupt = 0x%lx\n"
	"rax = 0x%lx\trbx = 0x%lx\nrcx = 0x%lx\trdx = 0x%lx\n"
	"rsp = 0x%lx\trbp = 0x%lx\nrsi = 0x%lx\trdi = 0x%lx\n"
	"r8 = 0x%lx\tr9 = 0x%lx\nr10 = 0x%lx\tr11 = 0x%lx\n"
	"r12 = 0x%lx\tr13 = 0x%lx\nr14 = 0x%lx\tr15 = 0x%lx\n"
	"cs = 0x%lx\trip = 0x%lx (0x%lx)\n"
	"cr2 = 0x%lx\tcr3 = 0x%lx\n",
	(int)my_cpu_id,
	stack->ss, stack->rflags,
	stack->error, stack->interrupt,
	stack->rax, stack->rbx, stack->rcx, stack->rdx,
	stack->rsp, stack->rbp, stack->rsi, stack->rdi,
	stack->r8, stack->r9, stack->r10, stack->r11,
	stack->r12, stack->r13, stack->r14, stack->r15,
	stack->cs, stack->rip, paging_phys_addr(stack->rip),
	read_cr2(), read_cr3()
	);
	if((stack->cs & 3) == 0){ // (it wasn't a program's)
		size_t offset;
		const char *name = ksyms_getsym(stack->rip, &offset);
		debug_printf("in <%s+0x%x>, from:\n", name, (u32)offset);
		debug_backtrace(stack->rbp);
	}
}
