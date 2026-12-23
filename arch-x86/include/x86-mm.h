//              ---- x86-mm.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

// kernel physical memory: each page has a count of the references to it
bool mm_phys_init(void);
bool mm_phys_is_info(pointer addr); // is it where these keep what they know ? (pages are mapped there as they're needed)
u32 mm_phys_refcount(pointer page); // how many times is this page referenced
