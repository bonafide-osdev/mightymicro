//              ---- bfos-mm.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

__BEGINC
bool mm_init(void);

// kernel virtual memory
bool mm_virt_init(void);
pointer mm_valloc(size_t len); // whole pages
pointer mm_malloc(size_t len);
pointer mm_realloc(pointer curr, size_t len); // move it to a block of another size (0 if there's no room: it's still there)
void mm_free(pointer address);

struct process_s;

// user-mode stuff: the running process's memory. (Pages are mapped when they're
// first used)
pointer vus_alloc(size_t size); // 0 if there's no room for it
bool vus_falloc(pointer start, size_t size); // at start: false if it's in use
bool vus_falloc_for(struct process_s *p, pointer start, size_t size); // another process's
bool vus_free(pointer address, size_t size); // (not what's shared, and it all has to be in use)
// SHARE_SIZE bytes that two processes (or one, twice) will share, at the same
// address in both. 0 if there's nowhere that neither uses. Then each stops using it
pointer vus_alloc_shared(struct process_s *a, struct process_s *b);
void vus_free_shared(struct process_s *p, pointer address);
// How much memory a process has allocated (or been given)
size_t vus_used(struct process_s *p);
__ENDC

// Are these all user addresses ?
#define check_addr(X,A) ((A) > 0 && (X) >= system.u_virt_start && (X) < system.u_virt_stop && (A) <= system.u_virt_stop - (X))
