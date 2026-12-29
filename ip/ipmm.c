//              ---- ipmm.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

bool ipmm_init(void){
	return true;
}

// It takes SHARE_SIZE bytes of addresses, whatever size it has to be, as the processes share
// a region: so what either of them puts there, the other one has
ipmm_cap_object_t *ipmm_object_create(cap_id caps[2], process_t *proc[2], size_t size){
	if(size == 0 || size > SHARE_SIZE){
		return NULL;
	}
	ipmm_cap_object_t *imo = (ipmm_cap_object_t *)mm_malloc(sizeof(ipmm_cap_object_t));
	if(imo == NULL){
		return NULL;
	}
	size_t pages = (size - 1) / PAGE_SIZE + 1;
	imo->region = region_create_shared(pages);
	if(imo->region == NULL){
		mm_free((pointer)imo);
		return NULL;
	}
	imo->block = vus_alloc_shared(proc[0], proc[1]);
	if(imo->block == 0){
		region_release(imo->region);
		mm_free((pointer)imo);
		return NULL;
	}
	imo->block_size = pages * PAGE_SIZE;
	lock_init(&imo->lock);
	bool ok = true;
	for(int i = 0; i < 2; i++){
		imo->proc[i] = proc[i];
		imo->cap[i] = caps[i];
		if(i == 0 || proc[1] != proc[0]){
			ok = region_share(proc[i]->address_space, imo->block, imo->region) && ok;
		}
	}
	if(!ok){
		for(int i = 0; i < 2; i++){
			region_share(proc[i]->address_space, imo->block, NULL);
			vus_free_shared(proc[i], imo->block);
		}
		region_release(imo->region);
		mm_free((pointer)imo);
		return NULL;
	}
	return imo;
}

void ipmm_object_close(ipmm_cap_object_t *imo, process_t *p, cap_id cap){
	lock_grab(&imo->lock);
	int side = (imo->proc[0] == p && imo->cap[0].id == cap.id) ? 0 : 1;
	process_t *other = imo->proc[!side];
	imo->proc[side] = NULL;
	if(other != p){
		region_share(p->address_space, imo->block, NULL);
		vus_free_shared(p, imo->block);
	}
	lock_release(&imo->lock);
	if(other == NULL){
		region_release(imo->region);
		mm_free((pointer)imo);
	}
}

bool ipmm_details(cap_id cap, pointer address, pointer size, pointer endian){
	process_t *p = running_proc();
	pointer block = 0;
	size_t block_size = 0;
	lock_grab(&p->caps->l);
	cap_t *c = cap_find(p, cap);
	if(c != NULL && c->kernel.type == ipmm_cap_t){
		block = c->info.imo->block;
		block_size = c->info.imo->block_size;
	}
	lock_release(&p->caps->l);
	if(block == 0){
		return false;
	}
	*((pointer *)address) = block;
	*((size_t *)size) = block_size;
	*((bool *)endian) = false; // (it's this machine)
	return true;
}

// Is it one of our ipmm caps ?
static bool ipmm_check(cap_id cap){
	process_t *p = running_proc();
	lock_grab(&p->caps->l);
	cap_t *c = cap_find(p, cap);
	bool is_ipmm = c != NULL && c->kernel.type == ipmm_cap_t;
	lock_release(&p->caps->l);
	return is_ipmm;
}

bool ipmm_update(cap_id cap){
	// this is single-box only, updates are automagical
	return ipmm_check(cap);
}
