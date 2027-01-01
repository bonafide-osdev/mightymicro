//              ---- x86-cpuid.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

bool cpuid_check_flag(u8 id); // does the processor have the feature that's bit 'id' of edx ?
void cpuid_random_init(void); // start making random numbers
void cpuid_random_event(u8 irq); // a device has interrupted, so there's more to make them from
void cpuid_random_tick(void); // the clock has ticked
bool cpuid_check_extended_flag(u8 id); // the same for AMD's features
