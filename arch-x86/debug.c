//              ---- debug.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

#define SERIAL_PORT 0x3F8 // COM1 (initldr set it up)

// (nothing happens if there isn't one)
static void serial_out(char c){
	// Wait for there to be room
	unsigned int i = 0;
	while(!(inportb(SERIAL_PORT + 5) & 0x20) && i < 1000000){
		__asm__ volatile("pause");
		i++;
	}
	if(i < 1000000){
		outportb(SERIAL_PORT, c);
	}
}

void debug_char(char c){
	outportb(0xe9, c);
	serial_out(c);
	if(c == '\n') serial_out('\r');
}
