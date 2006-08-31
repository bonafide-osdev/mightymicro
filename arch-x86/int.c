//              ---- int.c ----
// this source code (making up part the MM kernel)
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
	if(apic_find()){
		// using apic (and ioapic)
		pic_disable(); // (the IRQs go to the ioapic)
		apic_init();
		isapic = true;
	}else{ // have to use the good old pic
		cpu_add(0, 0);
		pic_init(); // this starts the pit too
	}
	return true;
}

// Once there's memory to map things in
bool __attribute__((section("init"))) arch_int_init_mm(void){
	return !isapic || init_mm_apic();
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

// stack is where the interrupted code's registers are, and it returns where to
// get them from (another thread's, to switch to it)
pointer interrupt_handler(pointer stack) {
	// (it starts after ret_addr)
	arch_stack_t *interrupted = (arch_stack_t *)(stack - sizeof(u32));
	if(interrupted->interrupt == 14){
		pagefault_handler(interrupted);
	}
	return stack;
}
