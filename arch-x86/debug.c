//              ---- debug.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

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
#ifdef OUT_SCREEN
	screen_output(c);
#endif
}

// The kernel's functions, in order of address (made by ksyms.awk)
struct ksym {
	pointer address;
	const char *name;
};
extern const struct ksym ksyms[];

// The function an address is in, and how far into it
const char *ksyms_getsym(pointer address, size_t *offset)
{
	const char *name = "?";
	*offset = 0;
	for(size_t i = 0; ksyms[i].address != 0 && ksyms[i].address <= address; i++) {
		name = ksyms[i].name;
		*offset = address - ksyms[i].address;
	}
	return name;
}

struct frame {
	struct frame *ebp;
	pointer ret;
#ifdef ARCH_x86
	pointer arg[3]; // (if it has that many)
#endif
};

static bool is_frame(const struct frame *f)
{
	pointer p = (pointer)f;
	return p >= KERNEL_START && p % sizeof(pointer) == 0 && paging_phys_addr(p) != 0 && paging_phys_addr(p + sizeof(struct frame) - 1) != 0;
}

// Print the functions that called each other, from the one with this ebp
// (0: from the caller)
void debug_backtrace(pointer ebp)
{
	const struct frame *f = (const struct frame *)ebp;
	if(f == NULL) {
		f = __builtin_frame_address(0);
	}
	lock_grab(&print_lock); // (so it's all together)
	/* Step through, until we hit ebp = 0 (set in start.s, thread_start.s and
	   interrupts.s) */
	for(int i = 0; i < 30 && is_frame(f); i++, f = f->ebp) {
		size_t offset;
		// (a call that doesn't return can be the last thing in its function)
		const char *name = ksyms_getsym(f->ret - 1, &offset);
		debug_printf("0x%lx <%s+0x%x>", f->ret, name, (u32)offset + 1);
#ifdef ARCH_x86 // (AMD64's are in registers)
		const struct frame *caller = f->ebp;
		if(is_frame(caller)) {
			/* Its arguments are in the next stack frame */
			debug_printf(" (0x%lx, 0x%lx, 0x%lx)", caller->arg[0], caller->arg[1], caller->arg[2]);
		}
#endif
		debug_printf("\n");
	}
	lock_release(&print_lock);
}
