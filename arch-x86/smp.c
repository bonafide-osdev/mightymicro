//              ---- smp.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

// The other processors. initldr starts them in smp_entry (after start.s), at any
// time from when the first one gets to the kernel

static gdt_descriptor gdts[MAX_CPUS][GDT_ENTRIES]; // (the first one uses gdt.inc's)

cpu_vars_t cpu_vars[MAX_CPUS]; // (start.s uses the first one)

static atomic_t can_setup = 0; // everything's there that they need to get ready
static atomic_t can_run = 0; // and there are threads to run
static atomic_t ready = 1; // how many are
static atomic_t online[MAX_CPUS]; // which are

gdt_descriptor *my_gdt(void){
	return (my_cpu_id == 0) ? gdt : gdts[my_cpu_id];
}

bool cpu_init(void){
	cpu_vars[0].cpu = system.cpu[0];
	return true;
}

static void load_gdt(u32 id){
	struct {
		u16 limit;
		gdt_descriptor *base;
	} __attribute__((packed)) gdtr = { sizeof(gdts[id]) - 1, gdts[id] };
	cpu_vars[id].cpu = system.cpu[id];
	cpu_vars[id].id = id;
	memcpy(gdts[id], gdt, sizeof(gdts[id]));
#ifdef ARCH_AMD64
	pointer vars = (pointer)&cpu_vars[id]; // (that has a register of its own: see start.s)
	__asm__ volatile("lgdt %0; wrmsr" : : "m"(gdtr), "c"(MSR_GS_BASE), "a"((u32)vars), "d"((u32)(vars >> 32)) : "memory");
#else
	gdt_set_base(&gdts[id][GDT_TLS], (pointer)&cpu_vars[id]);
	__asm__ volatile("lgdt %0; movw %w1, %%gs" : : "m"(gdtr), "r"(GDT_TLS * sizeof(gdt_descriptor)) : "memory");
#endif
}

static void __attribute__((noreturn)) smp_run(u32 id){
	tss_init();
	init_ap_idt();
	apic_use_pic(false);
	fpu_init_cpu();
	paging_init_cpu();
	atomic_write(&online[id], 1);
	write_cr3(read_cr3()); // (flush_others didn't tell it about anything before that)
	atomic_inc(&ready);
	while(!atomic_read(&can_run)) short_wait();
	lock_queues(); // (the thread unlocks them)
	switch_to_thread(my_cpu->idle);
	halt(); // (it doesn't come back here)
}

// start.s calls this on the AP's
void smp_entry(void){
	while(!atomic_read(&can_setup)) short_wait();
	for(size_t i = 1; i < system.cpu_c; i++){
		if(system.cpu[i]->apic_id == apic_cpu_id()){
			load_gdt(i);
			smp_run(i);
		}
	}
	halt(); // (there are too many)
}

void smp_wait(void){
	atomic_write(&online[0], 1);
	atomic_write(&can_setup, 1);
	// (up to a second: reading this port takes a microsecond)
	for(int i = 0; i < 1000000 && atomic_read(&ready) < system.cpu_c; i++){
		inportb(0x80);
	}
	debug_printf("%i of %i processors are ready\n", (int)atomic_read(&ready), (int)system.cpu_c);
}

// What a processor does when there's nothing to do. It's never in a queue: yield
// knows where to find it
static void idle(thread_t *t){
	(void)t;
	while(1){
		yield();
		// (this is the only place in the kernel where interrupts are on: sti
		// is only true after hlt has started)
		__asm__ volatile("sti; hlt; cli");
	}
}

bool arch_start_cpus(void){
	for(size_t i = 0; i < system.cpu_c; i++){
		pointer stack = mm_valloc(STACK_SIZE);
		thread_t *t = (stack == 0) ? NULL : kernel_thread_create(kernel_process, idle, stack, STACK_SIZE);
		if(t == NULL) return false;
		t->affinity = &system.cpu[i]->runnable_queue; // (though it's never in it)
		system.cpu[i]->idle = t;
	}
	atomic_write(&can_run, 1);
	return true;
}

void arch_wake_cpu(size_t cpu){
	if(cpu != my_cpu_id && atomic_read(&online[cpu])){
		send_ipi(system.cpu[cpu]->apic_id, 0, RESCHEDULE_INT);
	}
}

// Have the other processors look for something better to run
void arch_tick(void){
	irq_tick();
	for(size_t i = 0; i < system.cpu_c; i++){
		arch_wake_cpu(i);
	}
}

// The kernel waits for locks with interrupts off, and what's waiting for the one
// that's held here has to answer too: so it has to be an NMI.
static pointer flush_page;
static atomic_t flush_wanted[MAX_CPUS];
static atomic_t flush_left;

void flush_others(pointer virt){
	size_t count = 0;
	bool tell[MAX_CPUS];
	for(size_t i = 0; i < system.cpu_c; i++){
		tell[i] = (i != my_cpu_id && atomic_read(&online[i]));
		if(tell[i]) count++;
	}
	if(count == 0) return;
	flush_page = virt;
	atomic_write(&flush_left, count);
	for(size_t i = 0; i < system.cpu_c; i++){
		if(tell[i]){
			atomic_write(&flush_wanted[i], 1);
			send_ipi(system.cpu[i]->apic_id, 4, 0);
		}
	}
	while(atomic_read(&flush_left) != 0) short_wait();
}

bool flush_handler(void){
	if(!atomic_read(&flush_wanted[my_cpu_id])) return false;
	atomic_write(&flush_wanted[my_cpu_id], 0);
	if(flush_page == FLUSH_ALL){
		write_cr3(read_cr3());
	}else{
		resetpg(flush_page);
	}
	atomic_dec(&flush_left);
	return true;
}
