//              ---- virt.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

// The kernel's memory (system.k_virt_start to k_virt_stop) is a list of
// blocks of whole pages, in order of address, some used and some free. Two free ones are never next to
// each other. Pages are mapped when they're first used (see pagefault_handler)
typedef struct vmblock_s {
	pointer start; // start of block
	size_t size; // how long is this block ?
	struct vmblock_s *prev; // the block before this one
	struct vmblock_s *next; // the block after this one (or the next spare one)
	bool free; // is this memory free ?
} vmblock_t;

// The ends of the list, which aren't blocks: so a block always has one each side
static vmblock_t vms, vme;

static vmblock_t *vmblocks; // where are all the blocks (at the end of that memory)
static u32 vmblocks_max; // how many there's room for
static u32 vmblocks_used; // how many of those have ever been used
static vmblock_t *vmblocks_spare; // the ones that aren't used any more

static lock_t vk_lock;

// (these are all with vk_lock)
static vmblock_t *vmblock_grab(void){
	vmblock_t *b = vmblocks_spare;
	if(b != NULL){
		vmblocks_spare = b->next;
	}else if(vmblocks_used < vmblocks_max){
		b = &vmblocks[vmblocks_used++];
	}
	return b;
}

static void vmblock_release(vmblock_t *b){
	b->next = vmblocks_spare;
	vmblocks_spare = b;
}

// Put b in the list, after p
static void vmblock_insert(vmblock_t *b, vmblock_t *p){
	b->prev = p;
	b->next = p->next;
	b->next->prev = b;
	p->next = b;
}

static void vmblock_remove(vmblock_t *b){
	b->prev->next = b->next;
	b->next->prev = b->prev;
	vmblock_release(b);
}

// Small pieces of memory come from pages of their own, each of which has only one
// size: so there's nothing to search, and pieces are never merged. This is at the
// start of each of those pages, and then the pieces are
typedef struct small_page_s {
	struct small_page_s *prev, *next; // others of this size with a free piece
	struct small_piece_s *free; // the first free piece (after it's been used once)
	u16 size; // which one (a place in small_sizes)
	u16 used; // how many pieces are
	u16 made; // how many have ever been: the rest of the page hasn't been touched
} small_page_t;

typedef struct small_piece_s { // (a free one)
	struct small_piece_s *next;
} small_piece_t;

#define SMALL_START ((sizeof(small_page_t) + 15) & ~(size_t)15)

// (as many as fit in a page, for the big ones. They're all aligned to 16 bytes)
static const u16 small_sizes[] = { 16, 32, 48, 64, 96, 128, 192, 256, 336, 496, 672, 1008, 1344, 2016 };
#define SMALL_SIZES (sizeof(small_sizes) / sizeof(small_sizes[0]))
#define SMALL_MAX 2016

static small_page_t *small_pages[SMALL_SIZES]; // those with a free piece
static lock_t small_lock; // (this is before vk_lock)

bool mm_is_heap(pointer address){
	return address >= system.k_virt_start && address < (pointer)vmblocks;
}

bool mm_virt_init(void) {
	vms.free = vme.free = false;
	vms.next = &vme;
	vme.prev = &vms;
	size_t size = (system.k_virt_stop - system.k_virt_start) / 32; // (4 meg of 128)
	size = (size + PAGE_SIZE - 1) & PAGE_MASK;
	vmblocks = (vmblock_t *)(system.k_virt_stop - size);
	vmblocks_max = size / sizeof(vmblock_t);
	vmblocks_used = 0;
	vmblocks_spare = NULL;
	vmblock_t *vb = vmblock_grab(); // it's all free
	vb->start = system.k_virt_start;
	vb->size = (pointer)vmblocks - vb->start;
	vb->free = true;
	vmblock_insert(vb, &vms);
	lock_init(&vk_lock);
	for(size_t i = 0; i < SMALL_SIZES; i++){
		small_pages[i] = NULL;
	}
	lock_init(&small_lock);
	return true;
}

static inline small_page_t *small_page_of(pointer address){
	return (small_page_t *)(address & PAGE_MASK);
}

static inline u32 small_count(const small_page_t *page){
	return (PAGE_SIZE - SMALL_START) / small_sizes[page->size];
}

static void small_link(small_page_t *page){
	page->prev = NULL;
	page->next = small_pages[page->size];
	if(page->next != NULL) page->next->prev = page;
	small_pages[page->size] = page;
}

static void small_unlink(small_page_t *page){
	if(page->prev != NULL) page->prev->next = page->next;
	else small_pages[page->size] = page->next;
	if(page->next != NULL) page->next->prev = page->prev;
}

pointer mm_malloc(size_t size){
	if(size == 0){
		return 0;
	}
	if(size > SMALL_MAX){
		return mm_valloc(size);
	}
	u16 n = 0;
	while(small_sizes[n] < size) n++;
	lock_grab(&small_lock);
	small_page_t *page = small_pages[n];
	if(page == NULL){
		page = (small_page_t *)mm_valloc(PAGE_SIZE);
		if(page == NULL){
			lock_release(&small_lock);
			return 0;
		}
		page->free = NULL;
		page->size = n;
		page->used = page->made = 0;
		small_link(page);
	}
	pointer piece = (pointer)page->free;
	if(piece != 0){
		page->free = page->free->next;
	}else{
		piece = (pointer)page + SMALL_START + page->made++ * small_sizes[n];
	}
	if(++page->used == small_count(page)){
		small_unlink(page);
	}
	lock_release(&small_lock);
	return piece;
}

static void small_free(pointer address){
	small_page_t *page = small_page_of(address);
	small_piece_t *piece = (small_piece_t *)address;
	lock_grab(&small_lock);
	assert(page->size < SMALL_SIZES && page->used > 0);
	assert((address - (pointer)page - SMALL_START) % small_sizes[page->size] == 0);
	if(page->used-- == small_count(page)){
		small_link(page);
	}
	piece->next = page->free;
	page->free = piece;
	// (keep the last one, or this could be over and over again)
	bool empty = (page->used == 0 && (page->prev != NULL || page->next != NULL));
	if(empty){
		small_unlink(page);
	}
	lock_release(&small_lock);
	if(empty){
		mm_free((pointer)page);
	}
}

// Looks from the end of memory
pointer mm_valloc(size_t size){
	if(size == 0 || size >= system.k_virt_stop - system.k_virt_start){
		return 0;
	}
	size = (size + PAGE_SIZE - 1) & PAGE_MASK; // whole pages
	if(!paging_promise(size / PAGE_SIZE)){
		debug_printf("VALLOC: no memory for 0x%zx\n", size);
		return 0;
	}
	lock_grab(&vk_lock);
	vmblock_t *c = vme.prev, *vb;
	pointer start = 0;
	for(; c != &vms; c = c->prev){
		if(c->free && c->size >= size){
			start = c->start + c->size - size;
			break;
		}
	}
	if(c != &vms && start == c->start){ // all of it
		c->free = false;
	}else if(c == &vms || (vb = vmblock_grab()) == NULL){
		debug_printf("VALLOC: no room for 0x%zx\n", size);
		start = 0;
	}else{
		// take the end of it
		vb->start = start;
		vb->size = size;
		vb->free = false;
		c->size -= vb->size;
		vmblock_insert(vb, c);
	}
	lock_release(&vk_lock);
	if(start == 0) paging_unpromise(size / PAGE_SIZE);
	return start;
}

void mm_free(pointer address){
	if(address % PAGE_SIZE != 0){ // (its page starts with a small_page_t)
		small_free(address);
		return;
	}
	lock_grab(&vk_lock);
	vmblock_t *vb = vms.next;
	while(vb != &vme && vb->start != address){
		vb = vb->next;
	}
	if(vb == &vme || vb->free){
		debug_printf("FREE: 0x%lx doesnt exist in the list\n", address);
		lock_release(&vk_lock);
		return;
	}
	pointer first = vb->start, last = vb->start + vb->size;
	vb->free = true;
	if(vb->prev->free){
		vb->start = vb->prev->start;
		vb->size += vb->prev->size;
		vmblock_remove(vb->prev);
	}
	if(vb->next->free){
		vb->size += vb->next->size;
		vmblock_remove(vb->next);
	}
	// (Whatever is mapped there isn't ours any more: it can be another process's
	// page directory)
	for(pointer i = first; i < last; i += PAGE_SIZE){
		if(paging_phys_addr(i) != 0){
			paging_unmap(i);
		}else{
			paging_unpromise(1); // (nothing used it)
		}
	}
	lock_release(&vk_lock);
}

// Change the size of some memory. It can move: what was in it is copied.
// (0 if there's no room, and it's still there)
pointer mm_realloc(pointer address, size_t size){
	size_t old;
	if(address % PAGE_SIZE != 0){
		old = small_sizes[small_page_of(address)->size];
	}else{
		lock_grab(&vk_lock);
		vmblock_t *vb = vms.next;
		while(vb != &vme && vb->start != address){
			vb = vb->next;
		}
		old = (vb != &vme && !vb->free) ? vb->size : 0;
		lock_release(&vk_lock);
	}
	if(old == 0){
		debug_printf("REALLOC: 0x%lx doesnt exist in the list\n", address);
		return 0;
	}
	if(size == old){
		return address;
	}
	pointer moved = mm_malloc(size);
	if(moved != 0){
		memcpy((void *)moved, (void *)address, (size < old) ? size : old);
		mm_free(address);
	}
	return moved;
}
