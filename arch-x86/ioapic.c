//              ---- ioapic.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

static u8 irq_redirect[16]; // which pin of the ioapic each irq is on

static u32 read_ioapic(u32 reg)
{
   volatile u32 * ioapic = (volatile u32*)system.arch.ioapic_addr;
   ioapic[0] = reg;
   return ioapic[4];
}

static void write_ioapic(u32 reg, u32 value)
{
   volatile u32 * ioapic = (volatile u32*)system.arch.ioapic_addr;
   ioapic[0] = reg;
   ioapic[4] = value;
}

bool __attribute__((section("init"))) ioapic_enable(void){
	if(system.arch.ioapic_addr == 0){ // it hasnt been found
		debug_printf("ioapic: doesnt have a valid address\n");
		return false;
	}
	int i;
	memcpy(irq_redirect, mb_info->irq_redirect, sizeof(irq_redirect));

	// (to the boot processor)
	ioapic_route_t route;
	route.lower.whole = 0;
	route.dest.upper = system.cpu[0]->apic_id << 24;
	route.lower.bitfield.mask = 1;
	for(i = 0; i < 16; i++){ // now lets turn everything off (for now)
		if(i != 0 && irq_redirect[i] == irq_redirect[0]) continue; // (the timer took its pin)
		route.lower.bitfield.trigger = irq_is_level(i);
		route.lower.bitfield.vector = (i == 0) ? CLOCK_INT : 0x20 + i; // (the others are where the pic would send them)
		idt_enable_kernel_mode(route.lower.bitfield.vector);
		write_ioapic(0x11+(irq_redirect[i]*2), route.dest.upper);
		write_ioapic(0x10+(irq_redirect[i]*2), route.lower.whole);
	}
	
	return true;
}

bool ioapic_enable_irq(u8 irq){
	if(system.arch.ioapic_addr == 0) return false;
	if(irq > 15){
		debug_printf("IOAPIC: trying to turn on irq %i which is too high\n",irq);
		return false;
	}
	ioapic_route_t route;
	route.dest.upper = read_ioapic(0x11+(irq_redirect[irq]*2));
	route.lower.whole = read_ioapic(0x10+(irq_redirect[irq]*2));
	route.lower.bitfield.mask = 0; // turn it on (stop masking)
	write_ioapic(0x11+(irq_redirect[irq]*2), route.dest.upper);
	write_ioapic(0x10+(irq_redirect[irq]*2), route.lower.whole);
	return true;
}

bool ioapic_disable_irq(u8 irq){
	if(system.arch.ioapic_addr == 0) return false;
	if(irq > 15){
		debug_printf("IOAPIC: trying to turn off irq %i which is too high\n",irq);
		return false;
	}
	ioapic_route_t route;
	route.dest.upper = read_ioapic(0x11+(irq_redirect[irq]*2));
	route.lower.whole = read_ioapic(0x10+(irq_redirect[irq]*2));
	route.lower.bitfield.mask = 1; // turn it off (start masking)
	write_ioapic(0x11+(irq_redirect[irq]*2), route.dest.upper);
	write_ioapic(0x10+(irq_redirect[irq]*2), route.lower.whole);
	return true;
}

bool ioapic_redirect_irq(u8 irq, u8 intr){
	if(system.arch.ioapic_addr == 0) return false;
	if(irq > 15){
		debug_printf("IOAPIC: trying to redirect irq %i which is too high\n",irq);
		return false;
	}
	ioapic_route_t route;
	route.dest.upper = read_ioapic(0x11+(irq_redirect[irq]*2));
	route.lower.whole = read_ioapic(0x10+(irq_redirect[irq]*2));
	route.lower.bitfield.vector = intr;
	write_ioapic(0x11+(irq_redirect[irq]*2), route.dest.upper);
	write_ioapic(0x10+(irq_redirect[irq]*2), route.lower.whole);
	return true;
}
