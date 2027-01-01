//              ---- apic.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

static volatile u32 *local_apic = NULL; // base address of the local apic chip

static inline void apic_write(u32 offset,u32 value){
	local_apic[offset/4] = value;
}

static inline u32 apic_read(u32 offset){
	return local_apic[offset/4];
}

u32 apic_cpu_id(void){
	if(local_apic != NULL)
		return ((apic_read(0x20)) >> 24);
	else
		return 0;
}

void apic_eoi(void){
	apic_write(APIC_EOI, 0);
}

#define LINT_PIC 0x700 // (the pic says which interrupt it is)
#define LINT_OFF 0x10000

void apic_use_pic(bool use){
	apic_write(APIC_LINT0, use ? LINT_PIC : LINT_OFF);
}

bool send_ipi(u8 id, u8 mode, u8 vector){
	size_t i;
	if(apic_read(APIC_ICR1) & 0x1000){
		debug_printf("ERROR: previous send not complete\n");
	}
	apic_write(APIC_ICR2, (id << 24)); // set the destination
	apic_write(APIC_ICR1, 0x4000 | ((mode & 0xf) << 8) | (vector & 0xff)); // set the data
	i = 0;
	while((apic_read(APIC_ICR1) & 0x1000) && (i < 1000)){ i++; short_wait(); }; // wait for it to finish, give up eventualy tho
	return ((apic_read(APIC_ICR1) & 0x1000) ? false : true); // did it fail (still delivering) or succeed ?
}

// Map one of the chips (they're after all the memory)
static pointer __attribute__((section("init"))) map_chip(pointer addr){
	pointer mapped = mm_valloc(PAGE_SIZE);
	if(mapped != 0){
		paging_map(mapped, addr, WRITABLE | PRESENT);
	}
	return mapped;
}

// initldr has set it up, and found the ioapic: they have to be mapped somewhere
bool __attribute__((section("init"))) apic_init(void){
	local_apic = (volatile u32 *)map_chip(system.arch.apic_addr);
	if(local_apic == NULL){
		return false;
	}
	idt_enable_kernel_mode(APIC_TIMER_INT);
	idt_enable_kernel_mode(APIC_LINT0_INT);
	idt_enable_kernel_mode(APIC_LINT1_INT);
	idt_enable_kernel_mode(APIC_ERROR_INT);
	idt_enable_kernel_mode(APIC_SPURIOUS_INT);
	for(int i = 0; i < MESSAGE_IRQS; i++){
		idt_enable_kernel_mode(MESSAGE_INT + i);
	}
	if(system.arch.ioapic_addr != 0){
		system.arch.ioapic_addr = map_chip(system.arch.ioapic_addr);
		if(system.arch.ioapic_addr == 0) return false;
	}
	if(ioapic_enable()){
		apic_use_pic(true);
		pit_init();
	}
	return true;
}
