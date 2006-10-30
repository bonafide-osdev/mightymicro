//              ---- x86-tasks.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

typedef struct {
	u16 limit1;
	u16 base3;
	u8 base2;
	u8 access;
	u8 gran_lim2;
	u8 base1;
} __attribute__((packed)) gdt_descriptor;

// (these are in gdt.inc: one for each processor)
extern gdt_descriptor tss_area[256];
extern u32 tss_offset; // where they start in the gdt

// This processor's
void tss_init(void);
void tss_set_stack(pointer stack); // which stack interrupts use, when a program's running
