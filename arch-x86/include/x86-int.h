//              ---- x86-int.h ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

bool arch_int_init(void);
bool arch_int_init_mm(void);
pointer interrupt_handler(pointer stack); // (interrupts.s calls it)

// Say that an interrupt has been dealt with
void eoi(void);
// Let an irq happen, or not
bool int_on(u8 irq);
bool int_off(u8 irq);

// Just a few functions for playing with the IDT
bool idt_init(void); // setups up and loads the idt (boot cpu ONLY!!!!)

// These are exported from interrupts.s (and shouldn't be called directly)
void idt_set_permissions(int i, int perm);
void init_idt_asm(void);
void init_ap_idt(void); // just loads the already created idt (AP's run this!!)

#define idt_enable_user_mode(i) idt_set_permissions(i, 0xE)
#define idt_enable_kernel_mode(i) idt_set_permissions(i, 0x8)
#define idt_disable(i) idt_set_permissions(i, 0)

/* pic stuff */
bool pic_init(void);
void pic_disable(void);
bool pic_disable_irq(u8 irq);
bool pic_enable_irq(u8 irq);
void pic_reset(void);
/* apic stuff */

#define APIC_TIMER_INT 0xf0 // the interrupt that its timer causes

#define MP_FLT_SIGNATURE 0x5f504d5f

#define APIC_ID		0x20	// Local APIC ID Register				[R/W]
#define APIC_VER	0x30	// Local APIC Version Register				[R]
#define APIC_TPR	0x80	// Task Priority Regster				[R/W]
#define APIC_APR	0x90	// Arbitration Priority Register (Not on P4/Xeon)	[R]
#define APIC_PPR	0xA0	// Processor Priority Register				[R]
#define APIC_EOI	0xB0	// EOI Register						[W]
#define APIC_LDR	0xD0	// Logical Destination Register				[R/W]
#define APIC_DFR	0xE0	// Destination Format Register				bits 0-27 [R] , bits 28-31 [R/W]
#define APIC_SIVR	0xF0	// Spurious Interrupt Vector Register			bits 0-8 [R/W] , bits 9-31 [R]
#define APIC_ISR_START	0x100	// In-Service Register					[R]
#define APIC_ISR_END	0x170	// 
#define APIC_TMR_START	0x180	// Trigger Mode Register				[R]
#define APIC_TMR_END	0x1F0	// 
#define APIC_IRR_START	0x200	// Interrupt Request Register				[R]
#define APIC_IRR_END	0x270	// 
#define APIC_ESR	0x280	// Error Status Register				[R]
#define APIC_ICR1	0x300	// Interrupt Command Register 	[0-31]			[R/W]
#define APIC_ICR2	0x310	// Interrupt Command Register	[32-63]			[R/W]
#define APIC_LVT_T	0x320	// LVT Timer Register					[R/W]
#define APIC_LVT_TSR	0x330	// LVT Thermal Sensor Register (P4/Xeon only)		[R/W]
#define APIC_LVT_PMC	0x340	// LVT Performance Monitoring Counters Register (Pent Pro) [R/W]
#define APIC_LINT0	0x350	// LVT LINT0 Register					[R/W]
#define APIC_LINT1	0x360	// LVT LINT1 Register					[R/W]
#define APIC_LVT_ER	0x370	// LVT Error Register					[R/W]
#define APIC_ICR	0x380	// Initial Count Register				[R/W]
#define APIC_CCR	0x390	// Current Count Register				[R]
#define APIC_DCR	0x3E0	// Divide Configuration Register			[R/W]

typedef struct mp_config_table_s {
	u32 signature;       /* "PCMP" */
	u16 table_len;     /* length of this structure */
	u8 mp_rev;         /* spec supported, 1 for 1.1 or 4 for 1.4 */
	u8 checksum;       /* checksum, all bytes add up to zero */
	char oem[8];                  /* oem identification, not null-terminated */
	char product[12];             /* product name, not null-terminated */
	void *oem_table_ptr;          /* addr of oem-defined table, zero if none */
	u16 oem_len;       /* length of oem table */
	u16 num_entries;   /* number of entries in base table */
	u32 apic;            /* address of apic */
	u16 ext_len;       /* length of extended section */
	u8 ext_checksum;   /* checksum of extended table entries */
} mp_config_table_t;

typedef struct mp_ext_pe_s {
	u8 type;
	u8 apic_id;
	u8 apic_version;
	u8 cpu_flags;
	u32 signature;       /* stepping, model, family, each four bits */
	u32 feature_flags;
	u32 res1, res2;
} mp_ext_pe_t;

typedef struct mp_ext_ioapic_s {
	u8 type;
	u8 ioapic_id;
	u8 ioapic_version;
	u8 ioapic_flags;
	u32 *addr;
} mp_ext_ioapic_t;

typedef struct mp_ext_bus_s {
	u8 type;
	u8 bus_id;
	char          name[6];
} mp_ext_bus_t;

typedef struct mp_ext_int_s {
	u8 type; // type = 3
	u8 itype; // interrupt type
	u16 flags; // flags , PO and EL
	u8 src_bus; // source bus id
	u8 src_irq; // source interrupt (from the old bus)
	u8 dest_apic; // who it gets sent to 0xFF == all
	u8 dest_intin; // which pin it gets sent to on the IO APIC
} mp_ext_int_t;

typedef struct mp_flt_struct_s {
	u32 signature;       /* "_MP_" */
	mp_config_table_t *mpc;  /* address of mp configuration table */
	u8 mpc_len;        /* length of this structure in 16-byte units */
	u8 mp_rev;         /* spec supported, 1 for 1.1 or 4 for 1.4 */
	u8 checksum;       /* checksum, all bytes add up to zero */
	u8 mp_feature_1;   /* mp system configuration type if no mpc */
	u8 mp_feature_2;   /* imcrp */
	u8 mp_feature_3, mp_feature_4, mp_feature_5; /* reserved */
} mp_flt_struct_t;


extern u8 irq_redirect[16];

bool apic_find(void);
bool apic_init(void);
bool init_ap_apic(void);
bool init_mm_apic(void);
void apic_eoi(void);
u32 apic_cpu_id(void);
bool send_ipi(u8 id, u8 mode, u8 vector);
bool wakeup_AP_via_INIT(u8 phys_apicid, pointer start_eip);
/* io apic */

struct ioapic_route_s {
	union { struct {
		u32	vector		:  8,
			delivery_mode	:  3,	/* 000: FIXED
						 * 001: lowest prio
						 * 111: ExtINT
						 */
			dest_mode	:  1,	/* 0: physical, 1: logical */
			delivery_status	:  1,
			polarity	:  1,
			irr		:  1,
			trigger		:  1,	/* 0: edge, 1: level */
			mask		:  1,	/* 0: enabled, 1: disabled */
			__reserved_2	: 15;
		} bitfield;
		u32 whole;
	} lower;
	union {		struct { u32
					__reserved_1	: 24,
					physical_dest	:  4,
					__reserved_2	:  4;
			} physical;

			struct { u32
					__reserved_1	: 24,
					logical_dest	:  8;
			} logical;
			u32 upper;
	} dest;

} __attribute__ ((packed));

typedef struct ioapic_route_s ioapic_route_t;

bool ioapic_enable(void);
bool ioapic_enable_irq(u8 irq);
bool ioapic_disable_irq(u8 irq);
// connect irq (irq) to processor interrupt (intr)
bool ioapic_redirect_irq(u8 irq, u8 intr);
