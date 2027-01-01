//              ---- int.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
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

// PCI devices can share an IRQ, so theirs last until they've been dealt with. The
// others are only there for a moment. The BIOS sets these registers to say which
// are which, a bit for each (the pic uses them itself)
#define ELCR_1 0x4D0
#define ELCR_2 0x4D1
#define NEVER_LEVEL 0x2107 // (the timer, keyboard, second pic, clock and FPU)
static u16 level_irqs = 0;

static void __attribute__((section("init"))) find_level_irqs(void){
	u16 elcr = inportb(ELCR_1) | (inportb(ELCR_2) << 8);
	if((elcr & NEVER_LEVEL) == 0){ // (or it doesn't have them)
		level_irqs = elcr;
	}
}

bool irq_is_level(u8 irq){
	return irq < 16 && (level_irqs & (1 << irq)) != 0;
}

// The BIOS says which of the pic's IRQs each PCI device's wire goes to. They can be somewhere else on the ioapic, and only
// ACPI's programs say where: on real computers, the pins that have the same numbers can look like they're always asking.
// So these still come from the pic, and it has all of them if there isn't an ioapic
static bool from_pic(u8 irq){
	return !isapic || irq_is_level(irq);
}

bool __attribute__((section("init"))) arch_int_init(void){
	if(!idt_init()){
		return false;
	}
	find_level_irqs();
	cpuid_random_init();
	// now we need to determine whether we have apic or just a regular pic
	if(mb_info->apic){
		// using apic (and ioapic)
		pic_init_shared();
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

// (one that's a message doesn't have a wire to turn off, but the device only sends each one once)
bool int_on(u8 irq){
	if(irq >= WIRED_IRQS) return isapic;
	return from_pic(irq) ? pic_enable_irq(irq) : ioapic_enable_irq(irq);
}

bool int_off(u8 irq){
	if(irq >= WIRED_IRQS) return isapic;
	return from_pic(irq) ? pic_disable_irq(irq) : ioapic_disable_irq(irq);
}

#define IRQS (WIRED_IRQS + MESSAGE_IRQS)
static kernel_irq_handler irq_handlers[IRQS];
// (the queues' lock is for these too)
static queue_t irq_queue[IRQS]; // what's waiting for each one
static bool irq_missed[IRQS]; // there's been one, when nothing was
static bool irq_wanted[IRQS]; // something has waited for it before
// How many of the threads that the last one woke haven't waited again, for a wire that devices share. The device that
// asked still is until its driver has dealt with it, so if the first driver to wait turned the wire on, they'd all only
// be woken again. (If one takes too long, or has gone, the next tick turns it on)
static u32 irq_busy[WIRED_IRQS];

// A wire that devices share can be one that never goes quiet: something's asking that hasn't got a driver. Whatever waits
// for one of the others would turn it on again each time, and the computer wouldn't get anything else done. So it can only
// happen so many times before the next tick, and fewer if it's the same in that one
#define STORM_MOST 200 // (a USB 2 controller can have 80)
#define STORM_LEAST 100
static u32 irq_seen[WIRED_IRQS]; // since the last tick
static u32 irq_most[WIRED_IRQS]; // (0: STORM_MOST)

static bool irq_storm(u8 irq){
	return irq_is_level(irq) && irq_seen[irq] >= (irq_most[irq] ? irq_most[irq] : STORM_MOST);
}

void irq_tick(void){
	static bool said[WIRED_IRQS];
	u8 say = 0;
	lock_queues();
	for(u8 irq = 1; irq < WIRED_IRQS; irq++){
		if(irq_storm(irq)){
			const u32 less = (irq_most[irq] ? irq_most[irq] : STORM_MOST) / 2;
			irq_most[irq] = (less > STORM_LEAST) ? less : STORM_LEAST;
			if(irq_queue[irq].heap != NULL){
				int_on(irq); // (or else it's when something waits for it)
			}
			if(irq_most[irq] == STORM_LEAST && !said[irq]){
				said[irq] = true;
				say = irq;
			}
		}else{
			irq_most[irq] = 0;
			if(irq_busy[irq] != 0 && irq_queue[irq].heap != NULL){
				int_on(irq);
			}
		}
		irq_busy[irq] = 0;
		irq_seen[irq] = 0;
	}
	unlock_queues();
	if(say != 0) debug_printf("IRQ %u doesn't stop, so it has to wait for the clock\n", (unsigned)say);
}

bool set_kernel_irq(u8 irq, kernel_irq_handler handler){
	if(irq >= IRQS) return false;
	irq_handlers[irq] = handler;
	return int_on(irq);
}

bool wait_irq(pointer irq){
	if(irq == 0 || irq >= IRQS) return false; // (0's the kernel's)
	lock_queues();
	if(irq < WIRED_IRQS && irq_busy[irq] != 0) irq_busy[irq]--;
	const bool later = irq < WIRED_IRQS && (irq_busy[irq] != 0 || irq_storm(irq)); // (irq_tick turns it on)
	bool on = later || int_on(irq);
	irq_wanted[irq] = true;
	if(!on || irq_missed[irq]){
		irq_missed[irq] = false;
		unlock_queues();
		return on;
	}
	wait_on_locked(&irq_queue[irq]);
	return true;
}

#define MESSAGE_ADDRESS 0xFEE00000 // (whichever address the apic's registers have been moved to)

bool irq_message(pointer irq, struct irq_msg *message){
	if(!isapic || irq < WIRED_IRQS || irq >= IRQS) return false;
	// (to the boot processor, as all of the others are)
	*message = (struct irq_msg){ .address = MESSAGE_ADDRESS | (system.cpu[0]->apic_id << 12), .data = MESSAGE_INT + irq - WIRED_IRQS };
	return true;
}

static void irq_handler(u8 irq){
	if(irq_handlers[irq] == NULL){
		cpuid_random_event(irq);
		lock_queues();
		thread_t *t = pick_thread(&irq_queue[irq]);
		if(irq < WIRED_IRQS) irq_seen[irq]++;
		bool missed = (t == NULL), wanted = irq_wanted[irq] || irq_missed[irq]; // (say so once)
		if(missed || irq_is_level(irq)){
			// It's off until something waits for it again, as a device can keep
			// asking until it's dealt with. (The ioapic forgets those that come
			// while it's off, unless they're the sort that last, but one's enough)
			irq_missed[irq] = missed;
			int_off(irq);
		}
		u32 woken = 0;
		for(; t != NULL; t = pick_thread(&irq_queue[irq])){
			reschedule_thread_with_priority(t, finished_yesterday);
			woken++;
		}
		if(irq_is_level(irq)) irq_busy[irq] = woken;
		unlock_queues();
		// (A driver that's busy with the last one will ask again: a keyboard's arrow keys send
		// two codes, for one)
		if(!wanted) debug_printf("Got IRQ %i, which nothing has waited for\n", irq);
	}
	if(irq < WIRED_IRQS && from_pic(irq)){ // (before the handler, as that can switch threads)
		pic_reset();
	}else{
		eoi();
	}
	if(irq_handlers[irq] != NULL){
		irq_handlers[irq](irq);
	}
}

// The program that's running has done something that it can't. All of it ends, as its other
// threads could wait for this one for ever. Returns if it was the kernel
void program_fault(arch_stack_t *stack){
	if((stack->cs & 3) != 3 || my_cpu == NULL || running_thread() == NULL){
		return;
	}
	lock_grab(&print_lock); // (so it's all together)
	debug_printf("'%s' has crashed (interrupt 0x%x)\n", running_proc()->description, (u32)stack->interrupt);
	do_debug_printf(stack);
	lock_release(&print_lock);
	process_kill(running_proc());
	thread_delete_self();
}

static void handle_interrupt(arch_stack_t *stack) {
	if(stack->interrupt >= 0x20 && stack->interrupt < 0x20 + WIRED_IRQS){
		irq_handler(stack->interrupt - 0x20);
		return;
	}
	if(stack->interrupt >= PIC_INT && stack->interrupt < PIC_INT + WIRED_IRQS){
		const u8 irq = stack->interrupt - PIC_INT;
		if(!pic_spurious(irq)){
			irq_handler(irq);
		}
		return;
	}
	if(stack->interrupt >= MESSAGE_INT && stack->interrupt < MESSAGE_INT + MESSAGE_IRQS){
		irq_handler(stack->interrupt - MESSAGE_INT + WIRED_IRQS);
		return;
	}
	if(stack->interrupt >= SYSCALL_INT && stack->interrupt < SYSCALL_INT + SYSCALLS){
		stack_syscall(stack, stack->interrupt - SYSCALL_INT);
		return;
	}
	switch(stack->interrupt){
		case CLOCK_INT:
			cpuid_random_tick();
			irq_handler(0);
			return;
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
	program_fault(stack);
	lock_grab(&print_lock); // (so it's all together)
	debug_printf("DIDNT UNDERSTAND 0x%x\n", (u32)stack->interrupt);
	do_debug_printf(stack);
	lock_release(&print_lock);
	print_scheduling(); // (its locks come before print_lock)
	print_processes();
	halt();
}

// stack has the interrupted code's registers. (It's part of the running thread's,
// so this can switch to another one)
void interrupt_handler(arch_stack_t *stack) {
	handle_interrupt(stack);
	// It's about to go back to a program, so it doesn't have anything locked. (Not in an NMI: there
	// can't be another until this one returns, and flush_others would wait for that)
	if(stack->interrupt != 0x2 && (stack->cs & 3) == 3 && running_proc()->killed){
		thread_delete_self();
	}
}
