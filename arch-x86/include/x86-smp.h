//              ---- x86-smp.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

extern cpu_vars_t cpu_vars[]; // each one's
#define MSR_GS_BASE 0xC0000101 // (AMD64) where gs is
#define MSR_EFER 0xC0000080 // (AMD64) what's turned on
#define MSR_PAT 0x277 // what a page's flags say about caching: 8 bits for each of the 8 that they can be
#define EFER_NXE (1u << 11) // pages can have paging_not_code

// Wait for the other processors to have got here from initldr. (They don't run any
// threads until arch_start_cpus)
void smp_wait(void);

// A page isn't mapped where it was any more, or can't be written to: the other
// processors might still remember that it is. This returns once none does. (With
// paging_lock)
void flush_others(pointer virt);
// Interrupt 2 (NMI), which that uses. false: it wasn't for that
bool flush_handler(void);

// What arch_tick has the other processors do: look for something better to run
#define RESCHEDULE_INT 0x80
