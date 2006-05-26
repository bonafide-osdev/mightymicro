//              ---- bfos-mm.h ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

__BEGINC
bool mm_init(void);

// kernel virtual memory
bool mm_virt_init(void);
pointer mm_valloc(size_t len); // whole pages
pointer mm_malloc(size_t len); // (not whole pages)
void mm_free(pointer address); // (from mm_malloc)
__ENDC
