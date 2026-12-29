//              ---- bfos-regions.h ----
// this source code (making up part of the MM kernel)
// is copyright 2008 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

// What a program's memory is made of. An address space is a tree of regions, with the
// same shape as the processor's tables: the top one has regions of the level below,
// and so on down to level 1, which has pages. The processor's tables are made from
// this, and nothing reads them back. Regions can be in several trees: that's how
// processes share memory.
#define REGION_ENTRIES (PAGE_SIZE / sizeof(pointer)) // how many each has
#define REGION_SPAN(level) ((pointer)PAGE_SIZE << (LEVEL_BITS * ((level) - 1))) // how much one entry's for

typedef struct mem_region_s {
	u32 references; // how many regions have it, and whoever made it
	u32 level;
	size_t entries; // (the top one's are only those for programs)
	size_t promised; // how many pages have been promised, but aren't there yet: for the whole tree
	                 // (in the top one), or for this (if it's shared)
	size_t shared; // how many pages processes share here (0: it isn't for that)
	pointer *table; // the processor's table
	pointer phys; // (and where that is)
	union {
		struct mem_region_s **children; // (NULL: nothing's there)
		pointer *pages; // (level 1) where each page is, with these flags (0: there isn't one)
	};
} mem_region;

#define MR_WRITE 0x1
#define MR_READ 0x2 // (they all have this. What's in a page can be run if it has neither of the ones for writing:
                    // so nothing can be both written and run)
#define MR_COW 0x10 // copy on write: whoever writes to it gets a page of their own

#define MR_COMBINING 0x80 // (a screen's memory) what's written can wait, to go with what's next to it

#define MR_LATER 0x40 // (this without a page) there's only a promise of one when it's first used, if there's memory
#define MR_NEW 0x20 // (only for region_map) nothing's there, and no page has been promised for it

__BEGINC
void regions_init(void);

// A new address space, with only the kernel in it (NULL: there's no memory)
mem_region *region_create_address_space(void);
// Free everything in it that's a program's (which nothing can be using)
void region_empty(mem_region *as);
void region_free_address_space(mem_region *as);
// How much memory it has pages for (what it shares counts too)
size_t region_used(mem_region *as);

// These pages will be used (which nothing's at yet), so there has to be memory for them, and for
// the tables that say where they are. needed: false if it's only for those. false: there isn't.
// Every page that's used needs this first (or to be mapped with MR_NEW), and then region_unmap
bool region_promise(mem_region *as, pointer virt, size_t pages, bool needed);
// The same for pages that might not be used (it's for stacks): their tables are there, but nothing's
// promised. They get a page when they're used, if there's one left
void region_later(mem_region *as, pointer virt, size_t pages);
// Have the page at phys at virt, in place of what's there. (That's another reference to
// it.) false: there's no memory
bool region_map(mem_region *as, pointer virt, pointer phys, u32 flags);
void region_unmap(mem_region *as, pointer virt, size_t pages);
// Make sure that there's a page to read or write at an address: it can be a new one, or
// a copy. false: there's no memory, or it isn't a program's address
bool region_fault(mem_region *as, pointer virt, bool write);
// The page that's there after that, with another reference: mm_phys_free it (0: there isn't one)
pointer region_grab(mem_region *as, pointer virt, bool write);

// What processes can share: it's SHARE_SIZE bytes, but only this many pages can be used (NULL: there's
// no memory)
mem_region *region_create_shared(size_t pages);
void region_release(mem_region *mr); // (whoever made it doesn't need it any more)
// Have it at virt, in place of what's there (NULL: nothing). false: there's no memory
bool region_share(mem_region *as, pointer virt, mem_region *mr);
__ENDC
