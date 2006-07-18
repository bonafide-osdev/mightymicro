//              ---- ipmm.c ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

bool ipmm_init(void){
	return true;
}

ipmm_cap_object_t *ipmm_object_create(cap_id caps[2], process_t *proc[2]){
	(void)caps;
	(void)proc;
	return NULL; // (not written yet, so nobody can have an ipmm cap)
}

// Is it one of our ipmm caps ?
static bool ipmm_check(cap_id cap){
	process_t *p = running_proc();
	while(lock_grab(&p->caps->l)) wait();
	cap_t *c = cap_find(p, cap);
	bool is_ipmm = c != NULL && c->kernel.type == ipmm_cap_t;
	lock_release(&p->caps->l);
	return is_ipmm;
}

bool ipmm_details(cap_id cap, pointer address, pointer size, pointer endian){
	if(!ipmm_check(cap)){
		return false;
	}
	*((pointer *)address) = 0x0;
	*((pointer *)size) = 0x0;
	*((pointer *)endian) = 0x0;
	return false;
}

bool ipmm_update(cap_id cap){
	// this is single-box only, updates are automagical
	return ipmm_check(cap);
}

bool ipmm_destroy(cap_id cap){
	(void)cap;
	// well um deleting is a bit more difficult, however not too bad
	return false; // we just dont do it yet
}
