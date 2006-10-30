//              ---- int.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

bool __attribute__((section("init"))) idt_init(void){
	int i;

	// Load the IDTR
	init_idt_asm();

	// We leave the IRQs to irq.c
	// Syscall handlers can be called from user mode
	for (i = 0x30; i <= 0x4F; i++)
		idt_enable_user_mode(i);

	// But these ones aren't syscalls
	//idt_disable(0x38);
	//idt_disable(0x39);
	
	// IPI to re-schedule
	idt_enable_kernel_mode(0x50); 
	// Processor interrupts can only be called from kernel mode...
	for (i = 0; i < 32; i++)
		idt_enable_kernel_mode(i);

	return true;
}

static bool isapic = false;
atomic_t kstack_lock = 0; // (interrupts.s holds it while it's on next_kstack)

bool __attribute__((section("init"))) arch_int_init(void){
	if(!idt_init()){
		return false;
	}
	// now we need to determine whether we have apic or just a regular pic
	if(mb_info->apic){
		// using apic (and ioapic)
		pic_disable(); // (the IRQs go to the ioapic)
		isapic = true;
	}else{ // have to use the good old pic
		pic_init(); // this starts the pit too
	}
	return true;
}

// Once there's memory to map things in
bool __attribute__((section("init"))) arch_int_init_mm(void){
	return !isapic || apic_init();
}

void eoi(void){
	if(isapic){
		apic_eoi();
	}else{
		pic_reset();
	}
}

bool int_on(u8 irq){
	return (isapic) ? ioapic_enable_irq(irq) : pic_enable_irq(irq);
}

bool int_off(u8 irq){
	return (isapic) ? ioapic_disable_irq(irq) : pic_disable_irq(irq);
}

void do_debug_printf(const arch_stack_t *stack){
	// (the processor only pushes esp and ss when it was a program's)
	bool program = (stack->cs & 3) != 0;
	debug_printf("CPU%i:\nss = 0x%x\teflags = 0x%x\n"
	"error = 0x%x\tinterrupt = 0x%x\n"
	"eax = 0x%x\tebx = 0x%x\necx = 0x%x\tedx = 0x%x\n"
	"esp = 0x%x\tebp = 0x%x\nesi = 0x%x\tedi = 0x%x\n"
	"cs = 0x%x\teip = 0x%x (0x%x)\n"
	"cr2 = 0x%x\tcr3 = 0x%x\n",
	(int)my_cpu_id,
	program ? stack->ss : 0x10,
	stack->eflags,
	stack->error,
	stack->interrupt,
	stack->eax,
	stack->ebx,
	stack->ecx,
	stack->edx,
	program ? stack->esp : (pointer)&stack->esp,
	stack->ebp,
	stack->esi,
	stack->edi,
	stack->cs,
	stack->eip,
	paging_phys_addr(stack->eip),
	read_cr2(),
	read_cr3()
	);
}

// stack is where the interrupted code's registers are, and it returns where to
// get them from (another thread's, to switch to it)
pointer interrupt_handler(pointer stack) {
	// (it starts after ret_addr)
	arch_stack_t *interrupted = (arch_stack_t *)(stack - sizeof(u32));
	if(interrupted->interrupt >= 0x20 && interrupted->interrupt < 0x30){
		eoi(); // (an IRQ: nothing uses them yet)
		return stack;
	}
	switch(interrupted->interrupt){
		case 0x7:
			if(my_cpu == NULL || running_thread() == NULL){
				break; // (the kernel doesn't use it)
			}
			fpu_use();
			return stack;
		case 0xE:
			pagefault_handler(interrupted);
			return stack;
		case APIC_TIMER_INT:
		case APIC_LINT0_INT:
		case APIC_LINT1_INT:
		case APIC_ERROR_INT:
			eoi(); // (nothing uses them yet)
			return stack;
		case APIC_SPURIOUS_INT:
			return stack;
		case 0x10:
		case 0x13:
			fpu_fault();
			return stack;
		default:
			break;
	}
	debug_printf("DIDNT UNDERSTAND 0x%x\n", interrupted->interrupt);
	do_debug_printf(interrupted);
	halt();
}
