//              ---- x86-tasks.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

typedef struct {
	u16 limit1;
	u16 base3;
	u8 base2;
	u8 access;
	u8 gran_lim2;
	u8 base1;
} __attribute__((packed)) gdt_descriptor;

// Each processor has its own, for the last two
#ifdef ARCH_AMD64
#define GDT_ENTRIES 8 // (the TSS's is twice the size)
#else
#define GDT_ENTRIES 7
#endif
#define GDT_TLS 5
#define GDT_TSS 6
extern gdt_descriptor gdt[GDT_ENTRIES]; // the first processor's (in gdt.inc)
gdt_descriptor *my_gdt(void); // this one's
void gdt_set_base(gdt_descriptor *d, pointer base);

// This processor's
void tss_init(void);
void tss_set_stack(pointer stack); // which stack interrupts use, when a program's running
