//              ---- pic.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

void pic_reset(void){
	outportb(0x20,0x20);
	outportb(0xA0,0x20);
}

static void pic_mask_irq(u8 irq) {
	if (irq < 8)
		outportb(0x21, inportb(0x21) | (1 << irq));
	else
		outportb(0xA1, inportb(0xA1) | (1 << (irq - 8)));
}

static void pic_unmask_irq(u8 irq) {
	if (irq < 8)
		outportb(0x21, inportb(0x21) & ~(1 << irq));
	else
		outportb(0xA1, inportb(0xA1) & ~(1 << (irq - 8)));
}

static bool __attribute__((section("init"))) pit_init(void){
	outportb(0x43, 0x34);
	outportb(0x40, (0x1234dd / 100) % 256);
	outportb(0x40, (0x1234dd / 100) / 256);
	return true;
}

bool __attribute__((section("init"))) pic_init(void) {
	int i;
	// Program the PIC
	outportb(0x20, 0x11);
	outportb(0xa0, 0x11);
	outportb(0x21, 0x20);
	outportb(0xa1, 0x28);
	outportb(0x21, 0x04);
	outportb(0xa1, 0x02);
	outportb(0x21, 0x01);
	outportb(0xa1, 0x01);

	// Enable the interrupt handlers
	for (i = 0x20; i < 0x30; i++)
		idt_enable_kernel_mode(i);	

	// Leave only IRQ 2 enabled
	outportb(0x21, 0xFF);
	outportb(0xA1, 0xFF);
	pic_unmask_irq(2);

	// And, er, switch on the PIC
	pic_reset();
	pit_init();
	return true; // we should be checking, but ive never known it to fail
}

// Turn all its irqs off
void pic_disable(void){
	outportb(0x21, 0xFF);
	outportb(0xA1, 0xFF);
}

bool pic_enable_irq(u8 irq){
	if (irq == 0 || irq > 15) return false;
	pic_unmask_irq(irq);
	return true;
}

bool pic_disable_irq(u8 irq){
	if (irq == 0 || irq > 15) return false;	
	pic_mask_irq(irq);
	return true;
}
