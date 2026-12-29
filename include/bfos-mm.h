//              ---- bfos-mm.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

__BEGINC
bool mm_init(void);

// kernel virtual memory
bool mm_virt_init(void);
pointer mm_valloc(size_t len); // whole pages
pointer mm_malloc(size_t len);
pointer mm_realloc(pointer curr, size_t len); // move it to a block of another size (0 if there's no room: it's still there)
void mm_free(pointer address);
bool mm_is_heap(pointer address); // is this where those are ?

struct process_s;

// user-mode stuff: the running process's memory. (Pages are mapped when they're
// first used, but they're promised here: so there's always one then)
// 0 if there's no room for it. later: this many bytes at the start of it aren't promised, only found
// when they're used (if they can be). It's for stacks, which mostly aren't
pointer vus_alloc(size_t size, size_t later);
pointer vus_alloc_space(size_t size); // the same, for pages that whoever calls this has already
void vus_free_space(pointer address, size_t size); // (and if they weren't mapped there after all)
bool vus_falloc(pointer start, size_t size); // at start: false if it's in use
bool vus_falloc_for(struct process_s *p, pointer start, size_t size); // another process's
bool vus_free(pointer address, size_t size); // (not what's shared, and it all has to be in use)
// SHARE_SIZE bytes that two processes (or one, twice) will share, at the same
// address in both. 0 if there's nowhere that neither uses. Then each stops using it
pointer vus_alloc_shared(struct process_s *a, struct process_s *b);
void vus_free_shared(struct process_s *p, pointer address);
// Make sure that there's a page to read or write at an address, even if nobody asked for it to
// be allocated. false: there's no memory, or it isn't a program's address (or can't be written to)
bool vus_fault(struct process_s *p, pointer address, bool write);
// The page that's there after that, with another reference: mm_phys_free it (0: there isn't one)
pointer vus_grab(struct process_s *p, pointer address, bool write);
// Have the page at phys there (see region_map)
bool vus_map(struct process_s *p, pointer address, pointer phys, u32 flags);
void vus_empty(struct process_s *p); // free all of it
// How much memory a process has allocated (or been given)
size_t vus_used(struct process_s *p);
__ENDC

// Are these all user addresses ?
#define check_addr(X,A) ((A) > 0 && (X) >= system.u_virt_start && (X) < system.u_virt_stop && (A) <= system.u_virt_stop - (X))
