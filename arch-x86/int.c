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
	for (i = SYSCALL_INT; i < SYSCALL_INT + SYSCALLS; i++)
		idt_enable_user_mode(i);

	// IPI to re-schedule
	idt_enable_kernel_mode(RESCHEDULE_INT);
	// Processor interrupts can only be called from kernel mode...
	for (i = 0; i < 32; i++)
		idt_enable_kernel_mode(i);

	return true;
}

static bool isapic = false;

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
	if(isapic && !apic_init()){
		return false;
	}
	if(!set_kernel_irq(0, time_tick)){
		debug_printf("there isn't a timer\n");
	}
	return true;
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

#define IRQS 16
static kernel_irq_handler irq_handlers[IRQS];
// (the queues' lock is for these too)
static queue_t irq_queue[IRQS]; // what's waiting for each one
static bool irq_missed[IRQS]; // there's been one, when nothing was

bool set_kernel_irq(u8 irq, kernel_irq_handler handler){
	if(irq >= IRQS) return false;
	irq_handlers[irq] = handler;
	return int_on(irq);
}

bool wait_irq(pointer irq){
	if(irq == 0 || irq >= IRQS) return false; // (0's the kernel's)
	lock_queues();
	bool on = int_on(irq);
	if(!on || irq_missed[irq]){
		irq_missed[irq] = false;
		unlock_queues();
		return on;
	}
	wait_on_locked(&irq_queue[irq]);
	return true;
}

static void irq_handler(u8 irq){
	if(irq_handlers[irq] == NULL){
		lock_queues();
		thread_t *t = pick_thread(&irq_queue[irq]);
		bool missed = (t == NULL);
		if(missed){
			// It's off until something waits for it again, as a device can keep
			// asking until it's dealt with. (The ioapic forgets those that come
			// while it's off, but one's enough)
			irq_missed[irq] = true;
			int_off(irq);
		}
		for(; t != NULL; t = pick_thread(&irq_queue[irq])){
			reschedule_thread_with_priority(t, finished_yesterday);
		}
		unlock_queues();
		if(missed) debug_printf("Got IRQ %i\n", irq);
	}
	eoi(); // (before the handler, as that can switch threads)
	if(irq_handlers[irq] != NULL){
		irq_handlers[irq](irq);
	}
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

// stack has the interrupted code's registers. (It's part of the running thread's,
// so this can switch to another one)
void interrupt_handler(arch_stack_t *stack) {
	if(stack->interrupt >= 0x20 && stack->interrupt < 0x20 + IRQS){
		irq_handler(stack->interrupt - 0x20);
		return;
	}
	if(stack->interrupt >= SYSCALL_INT && stack->interrupt < SYSCALL_INT + SYSCALLS){
		stack->eax = syscall_do(stack->interrupt - SYSCALL_INT, stack->eax, stack->esi,
			stack->ecx, stack->edx, stack->edi);
		return;
	}
	switch(stack->interrupt){
		case 0x2:
			if(!flush_handler()){
				break; // (something's wrong with the hardware)
			}
			return;
		case 0x7:
			if(my_cpu == NULL || running_thread() == NULL){
				break; // (the kernel doesn't use it)
			}
			fpu_use();
			return;
		case 0xE:
			pagefault_handler(stack);
			return;
		case APIC_TIMER_INT:
		case APIC_LINT0_INT:
		case APIC_LINT1_INT:
		case APIC_ERROR_INT:
			eoi(); // (nothing uses them yet)
			return;
		case APIC_SPURIOUS_INT:
			return;
		case RESCHEDULE_INT:
			eoi();
			yield();
			return;
		case 0x10:
		case 0x13:
			fpu_fault();
			return;
		default:
			break;
	}
	lock_grab(&print_lock); // (so it's all together)
	debug_printf("DIDNT UNDERSTAND 0x%x\n", stack->interrupt);
	do_debug_printf(stack);
	lock_release(&print_lock);
	print_scheduling(); // (its locks come before print_lock)
	print_processes();
	halt();
}
