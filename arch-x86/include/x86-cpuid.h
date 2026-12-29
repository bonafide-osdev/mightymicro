//              ---- x86-cpuid.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

bool cpuid_check_flag(u8 id); // does the processor have the feature that's bit 'id' of edx ?
bool cpuid_check_extended_flag(u8 id); // the same for AMD's features
