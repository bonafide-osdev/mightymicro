//              ---- x86-int.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

bool arch_int_init(void);
bool arch_int_init_mm(void);
void interrupt_handler(arch_stack_t *stack); // (interrupts.s calls it)
void program_fault(arch_stack_t *stack); // end the program that did something wrong. It returns if it was the kernel

#define SYSCALL_INT 0x40 // the interrupts from here on are system calls
#define SYSCALLS 64
#define PIC_INT 0x30 // the pic's IRQs, when it's only used for some
#define MESSAGE_INT 0x90 // and these are the IRQs that don't have a wire

// Say that an interrupt has been dealt with
void eoi(void);
// What was interrupted (regs.c): show its registers
void do_debug_printf(const arch_stack_t *stack);
// where it was
pointer stack_pc(const arch_stack_t *stack);
// and do the system call that it wants
void stack_syscall(arch_stack_t *stack, u32 id);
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
bool pit_init(void); // the timer (IRQ 0), 100 times a second
void pic_init_shared(void); // use it with the ioapic
bool pic_spurious(u8 irq); // there wasn't really one. (It's been told, if it has to be)
bool pic_disable_irq(u8 irq);
bool pic_enable_irq(u8 irq);
void pic_reset(void);
/* apic stuff */

#define CLOCK_INT 0xe0 // IRQ 0, when there's an ioapic. The highest waiting is first, and devices can't keep the clock waiting
// (initldr chose these)
#define APIC_TIMER_INT 0xf0 // the interrupt that its timer causes
#define APIC_LINT0_INT 0xf1 // the pic, until apic_use_pic
#define APIC_LINT1_INT 0xf2
#define APIC_ERROR_INT 0xf3
#define APIC_SPURIOUS_INT 0xff // there was one, but it's gone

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

bool apic_init(void);
void apic_eoi(void);
void apic_use_pic(bool use); // does this processor get the pic's interrupts ? (Only one can)
u32 apic_cpu_id(void);
bool send_ipi(u8 id, u8 mode, u8 vector);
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

void irq_tick(void); // let those that had happened too often happen again
bool irq_is_level(u8 irq); // a device asks for it until it's dealt with
bool ioapic_enable(void);
bool ioapic_enable_irq(u8 irq);
bool ioapic_disable_irq(u8 irq);
// connect irq (irq) to processor interrupt (intr)
bool ioapic_redirect_irq(u8 irq, u8 intr);

// Set the time from the clock that keeps going (cmos.c)
void init_time(void);
