//              ---- x86-mm.h ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

// kernel physical memory: each page has a count of the references to it
bool mm_phys_init_first(void); // before paging
bool mm_phys_init(void); // after it
pointer mm_phys_alloc_pre(void); // allocates 1 page before mm_phys_init (0 if there's no room)
pointer mm_phys_alloc(void); // allocates 1 page, with one reference (0 if there's no room)
u32 mm_phys_reference(pointer page); // reference a physical page
u32 mm_phys_refcount(pointer page); // how many times is this page referenced
bool mm_phys_free(pointer page); // remove a reference: was it the last ?
