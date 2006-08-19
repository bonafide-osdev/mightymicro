//              ---- virt.c ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

struct vblock {
	pointer start;
	struct vblock *next;
	size_t size;
};

static pointer vk_ptr;
static struct vblock *vk_free; // the list of free memory
static struct vblock *vk_inuse; // the list of memory that the systems using

static void mm_add_free(struct vblock *t){
	t->next = vk_free;
	vk_free = t;
}

static void add_vkinuse(struct vblock *t){
	t->next = vk_inuse;
	vk_inuse = t;
}

static lock_t vk_lock;

bool mm_virt_init(void) {
	vk_ptr = system.k_virt_start;
	lock_init(&vk_lock);
	return true;
}

pointer mm_valloc(size_t len){
	len += (PAGE_SIZE - 1);
	len -= (len % PAGE_SIZE);
	if(len == 0 || len > system.k_virt_stop - vk_ptr){
		return 0;
	}
	pointer start = vk_ptr;
	vk_ptr += len;
	return start;
}

pointer mm_malloc(size_t len){
	if(!(len % 4096)){
		debug_printf("MALLOC: use valloc(0x%x); instead!!\n",len);
		return 0;
	}
	len = (len + 7) & ~7; // (keep the blocks aligned)
	pointer start = 0;
	lock_grab(&vk_lock);
	struct vblock *t = vk_free , *p = NULL, *n;
	while(t != NULL && t->size < len){
		p = t;
		t = t->next;
	}
	if(t != NULL){
		if(p != NULL){ // remove from the list
			p->next = t->next;
		}else{
			vk_free = t->next;
		}
		if(t->size > len + sizeof(struct vblock)){ // is there room for more ?
			n = (struct vblock *)(t->start + len); // create a new block (after our data)
			n->size = t->size - (len + sizeof(struct vblock));
			n->start = t->start + (len + sizeof(struct vblock));
			mm_add_free(n);
			t->size = len;
		}
		add_vkinuse(t);
		start = t->start;
	}else{ // we have to find another block
		n = (struct vblock *)mm_valloc(len + sizeof(struct vblock));
		if(n != NULL){
			n->start = (pointer)n + sizeof(struct vblock);
			n->size = len;
			add_vkinuse(n);
			start = n->start;
		}
	}
	lock_release(&vk_lock);
	return start;
}

void mm_free(pointer address){
	lock_grab(&vk_lock);
	struct vblock *p = NULL, *t = vk_inuse;
	while(t != NULL && t->start != address){
		p = t;
		t = t->next;
	}
	if(t == NULL){
		debug_printf("FREE: 0x%x doesnt exist in the list\n", address);
		lock_release(&vk_lock);
		return;
	}
	if(p == NULL){
		vk_inuse = t->next;
	}else{
		p->next = t->next;
	}
	mm_add_free(t);
	lock_release(&vk_lock);
}

pointer mm_realloc(pointer curr, size_t len){
	lock_grab(&vk_lock);
	struct vblock *t = vk_inuse;
	while(t != NULL && t->start != curr){
		t = t->next;
	}
	size_t size = (t != NULL) ? t->size : 0;
	lock_release(&vk_lock);
	if(t == NULL){
		debug_printf("REALLOC: 0x%x doesnt exist in the list\n", curr);
		return 0;
	}
	if(len == size){
		return curr;
	}
	pointer moved = mm_malloc(len);
	if(moved != 0){
		memcpy((void *)moved, (void *)curr, (len < size) ? len : size);
		mm_free(curr);
	}
	return moved;
}
