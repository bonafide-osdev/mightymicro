//              ---- virt.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// is copyright 2006 Nick Smallbourne, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

// The kernel's memory (system.k_virt_start to k_virt_stop) is a list of
// blocks, in order of address, some used and some free. Two free ones are never next to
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
	return true;
}

// Looks from the start of memory
pointer mm_malloc(size_t size){
	if(size != 0 && size % PAGE_SIZE == 0){ // whole pages
		return mm_valloc(size);
	}
	if(size == 0 || size >= system.k_virt_stop - system.k_virt_start){
		return 0;
	}
	size = (size + 7) & ~7; // (keep the blocks aligned)
	lock_grab(&vk_lock);
	vmblock_t *c = vms.next, *vb;
	// is there one that's exactly the size we need ?
	while(c != &vme && !(c->free && c->size == size)){
		c = c->next;
	}
	if(c != &vme){
		c->free = false;
		lock_release(&vk_lock);
		return c->start;
	}
	c = vms.next;
	while(c != &vme && !(c->free && c->size > size)){
		c = c->next;
	}
	if(c == &vme || (vb = vmblock_grab()) == NULL){
		debug_printf("MALLOC: no room for 0x%x\n", size);
		lock_release(&vk_lock);
		return 0;
	}
	// take the start of it
	vb->start = c->start;
	vb->size = size;
	vb->free = false;
	c->start += size;
	c->size -= size;
	vmblock_insert(vb, c->prev);
	pointer start = vb->start;
	lock_release(&vk_lock);
	return start;
}

// Looks from the end of memory
pointer mm_valloc(size_t size){
	if(size == 0 || size >= system.k_virt_stop - system.k_virt_start){
		return 0;
	}
	size = (size + PAGE_SIZE - 1) & PAGE_MASK; // whole pages
	lock_grab(&vk_lock);
	vmblock_t *c = vme.prev, *vb;
	pointer start = 0;
	for(; c != &vms; c = c->prev){
		if(c->free && c->size >= size){
			start = (c->start + c->size - size) & PAGE_MASK;
			if(start >= c->start){
				break;
			}
		}
	}
	if(c != &vms && start == c->start){ // all of it
		c->free = false;
	}else if(c == &vms || (vb = vmblock_grab()) == NULL){
		debug_printf("VALLOC: no room for 0x%x\n", size);
		start = 0;
	}else{
		// take the end of it (with what's left of the last page)
		vb->start = start;
		vb->size = c->start + c->size - start;
		vb->free = false;
		c->size -= vb->size;
		vmblock_insert(vb, c);
	}
	lock_release(&vk_lock);
	return start;
}

void mm_free(pointer address){
	lock_grab(&vk_lock);
	vmblock_t *vb = vms.next;
	while(vb != &vme && vb->start != address){
		vb = vb->next;
	}
	if(vb == &vme || vb->free){
		debug_printf("FREE: 0x%x doesnt exist in the list\n", address);
		lock_release(&vk_lock);
		return;
	}
	// The pages that some of it is in
	pointer first = vb->start & PAGE_MASK;
	pointer last = (vb->start + vb->size + PAGE_SIZE - 1) & PAGE_MASK;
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
	// Unmap those that nothing else is in. (Whatever is mapped there isn't
	// ours any more: it can be another process's page directory)
	if(first < vb->start){
		first += PAGE_SIZE;
	}
	if(last > vb->start + vb->size){
		last -= PAGE_SIZE;
	}
	for(pointer i = first; i < last; i += PAGE_SIZE){
		if(paging_phys_addr(i) != 0){
			paging_unmap(i);
		}
	}
	lock_release(&vk_lock);
}

// Change the size of some memory. It can move: what was in it is copied.
// (0 if there's no room, and it's still there)
pointer mm_realloc(pointer address, size_t size){
	lock_grab(&vk_lock);
	vmblock_t *vb = vms.next;
	while(vb != &vme && vb->start != address){
		vb = vb->next;
	}
	size_t old = (vb != &vme && !vb->free) ? vb->size : 0;
	lock_release(&vk_lock);
	if(old == 0){
		debug_printf("REALLOC: 0x%x doesnt exist in the list\n", address);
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
