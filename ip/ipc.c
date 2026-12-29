//              ---- ipc.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

bool ipc_init(void){
	return true;
}

// Everything that's sent has the next number, so that whoever waits for any message gets
// the oldest. What someone's told before they talk to you is always before what they say
static u32 next_order(void){
	static u32 order = 0;
	return __atomic_add_fetch(&order, 1, __ATOMIC_RELAXED);
}

ipc_cap_object_t *ipc_object_create(cap_id caps[2], process_t *proc[2]){
	ipc_cap_object_t *ico = (ipc_cap_object_t *)mm_malloc(sizeof(ipc_cap_object_t));
	if(ico == NULL){
		return NULL;
	}
	lock_init(&ico->lock);
	for(int i = 0; i < 2; i++){
		ico->mesgs[i] = NULL; // nothing yet
		ico->waiting[i] = 0;
		ico->proc[i] = proc[i];
		ico->cap[i] = caps[i];
		ico->told[i] = false;
	}
	return ico;
}

void ipc_wake(process_t *p){
	thread_t *t;
	lock_queues();
	p->ipc_wakes++;
	while((t = pick_thread(&p->ipc_queue)) != NULL){
		reschedule_thread(t);
	}
	unlock_queues();
}

int ipc_object_end(ipc_cap_object_t *ico, process_t *p, cap_id cap){
	for(int i = 0; i < 2; i++){
		// (the ids alone can be the same, in two processes)
		if(ico->proc[i] == p && ico->cap[i].id == cap.id){
			return i;
		}
	}
	return -1;
}

static size_t mesg_size(size_t size, size_t caps){
	return sizeof(ipc_mesg_t) + ((size + 3) & ~3) + caps * sizeof(cap_id);
}

bool ipc_object_has_caps(ipc_cap_object_t *ico, int side){
	bool has = false;
	lock_grab(&ico->lock);
	for(ipc_mesg_t *im = ico->mesgs[side]; im != NULL; im = im->next){
		if(im->cdone < im->clen){
			has = true;
		}
	}
	lock_release(&ico->lock);
	return has;
}

ipc_mesg_t *ipc_object_close(ipc_cap_object_t *ico, int side){
	lock_grab(&ico->lock);
	ipc_mesg_t *waiting = ico->mesgs[side]; // (what it sent can still be received)
	ico->mesgs[side] = NULL;
	ico->waiting[side] = 0;
	ico->proc[side] = NULL;
	ico->gone_order = next_order();
	process_t *other = ico->proc[!side]; // (if it's gone, nothing is waiting for that end either)
	if(other != NULL) process_grab(other); // (it could close its end as soon as this is unlocked)
	lock_release(&ico->lock);
	if(other == NULL){
		mm_free((pointer)ico);
	}else{
		ipc_wake(other);
		process_release(other);
	}
	return waiting;
}

// The object of one of our ipc caps, locked, and which end we are. NULL if it
// isn't a cap for this
static ipc_cap_object_t *ipc_grab_object(cap_id cap, int *me){
	process_t *p = running_proc();
	ipc_cap_object_t *ico = NULL;
	lock_grab(&p->caps->l);
	cap_t *c = cap_find(p, cap);
	if(c != NULL && c->kernel.type == ipc_cap_t){
		ico = c->info.ico;
		lock_grab(&ico->lock);
		*me = ipc_object_end(ico, p, cap);
	}
	lock_release(&p->caps->l);
	return ico;
}

// Can this message be sent ? (with the object locked)
static bool can_send(ipc_cap_object_t *ico, int other, size_t needed){
	if(ico->proc[other] == NULL){
		debug_printf("OTHER END IS GONE\n");
		return false;
	}
	if(needed > IPC_SIZE - ico->waiting[other]){
		debug_printf("OTHER END CANT HANDLE THIS\n"); // its not gonna fit
		return false;
	}
	return true;
}

// The caps are moved to the other end's process as it's sent (a cap that can't
// be is 0 in the message)
bool ipc_reply(cap_id cap, pointer message, size_t size, cap_id *transfer, size_t transfer_max){
	int me;
	if(size == 0 || size > IPC_SIZE || transfer_max > IPC_SIZE / sizeof(cap_id)){
		return false;
	}
	process_t *p = running_proc();
	for(size_t i = 0; i < transfer_max; i++){
		lock_grab(&p->caps->l);
		bool ours = (cap_find(p, transfer[i]) != NULL);
		lock_release(&p->caps->l);
		if(transfer[i].id == cap.id || !ours){
			debug_printf("CANT SEND CAP 0x%x\n", transfer[i].id);
			return false;
		}
	}
	ipc_mesg_t *im = (ipc_mesg_t *)mm_malloc(mesg_size(size, transfer_max));
	if(im == NULL){
		return false;
	}
	im->len = size;
	im->clen = transfer_max;
	im->done = im->cdone = 0;
	im->next = NULL;
	im->caps = (cap_id *)&im->data[(size + 3) & ~3];
	memcpy(im->data, (void *)message, size);
	
	ipc_cap_object_t *ico = ipc_grab_object(cap, &me);
	if(ico == NULL){
		debug_printf("ipc_reply: 0x%x isn't an ipc cap\n", cap.id);
		mm_free((pointer)im);
		return false; // this isnt a valid cap for this op
	}
	process_t *other = NULL;
	bool ret = can_send(ico, !me, mesg_size(size, transfer_max));
	if(ret && transfer_max > 0){
		lock_release(&ico->lock); // (cap_move needs it)
		for(size_t i = 0; i < transfer_max; i++){
			im->caps[i] = cap_move(transfer[i], cap);
		}
		ico = ipc_grab_object(cap, &me);
		if(ico == NULL){ // (another thread destroyed it meanwhile)
			mm_free((pointer)im);
			return false;
		}
		ret = can_send(ico, !me, mesg_size(size, transfer_max));
	}
	if(ret){
		ipc_mesg_t **last = &ico->mesgs[!me];
		while(*last != NULL){
			last = &(*last)->next;
		}
		im->order = next_order();
		*last = im;
		ico->waiting[!me] += mesg_size(size, transfer_max);
		other = ico->proc[!me];
		process_grab(other); // (it could close its end as soon as this is unlocked)
	}else{
		mm_free((pointer)im);
	}
	lock_release(&ico->lock);
	if(other != NULL){
		ipc_wake(other);
		process_release(other);
	}
	return ret;
}

// Is there something to receive at this end ? The last thing is that the other's gone,
// which whoever waits for any message is told once
static bool has_news(const ipc_cap_object_t *ico, int me){
	return ico->mesgs[me] != NULL || (ico->proc[!me] == NULL && !ico->told[me]);
}

void ipc_process_ended(process_t *p){
	p->ended_order = next_order();
	__atomic_store_n(&p->ended, true, __ATOMIC_RELEASE);
	// (anything can have a cap for it, and this doesn't happen often. Those that don't look again, and wait)
	lock_grab(&system.process_l);
	for(process_t *other = system.process; other != NULL; other = other->next){
		ipc_wake(other);
	}
	lock_release(&system.process_l);
}

static bool process_ended(const cap_t *c){
	return c->info.process != NULL && __atomic_load_n(&c->info.process->ended, __ATOMIC_ACQUIRE);
}

// Has the process that this cap is for ended ? told: they know now. can_wait is set if it hasn't, but could
static bool ipc_check_process(cap_id cap, bool told, bool *can_wait){
	process_t *p = running_proc();
	bool ended = false;
	lock_grab(&p->caps->l);
	cap_t *c = cap_find(p, cap);
	if(c != NULL && c->kernel.type == process_cap_t){
		ended = process_ended(c);
		if(!ended) *can_wait = true;
		if(ended && told) c->told = true;
	}
	lock_release(&p->caps->l);
	return ended;
}

// The one of our caps that has the oldest thing to receive, or 0
static cap_id ipc_find_data(void){
	process_t *p = running_proc();
	cap_id found = { 0 };
	lock_grab(&p->caps->l);
	u32 oldest = 0;
	for(u32 i = 0; i < p->caps->size; i++){
		cap_t *c = &p->caps->table[i];
		if(c->kernel.type == process_cap_t && !c->told && process_ended(c)){
			const u32 order = c->info.process->ended_order;
			if(found.id == 0 || (s32)(order - oldest) < 0){
				found = c->id;
				oldest = order;
			}
		}
		if(c->kernel.type != ipc_cap_t){
			continue;
		}
		ipc_cap_object_t *ico = c->info.ico;
		lock_grab(&ico->lock); // (another thread could be receiving it)
		int me = ipc_object_end(ico, p, c->id);
		if(has_news(ico, me)){
			u32 order = (ico->mesgs[me] != NULL) ? ico->mesgs[me]->order : ico->gone_order;
			if(found.id == 0 || (s32)(order - oldest) < 0){ // (they can go around)
				found = c->id;
				oldest = order;
			}
		}
		lock_release(&ico->lock);
	}
	lock_release(&p->caps->l);
	return found;
}

// Receives (what's left of) one message. If there's no room for all of its data,
// the rest is for the next time. Once all of that is received the message is
// gone, and so are any caps that there was no room for. The end of 'transfer' is
// filled with 0s
static size_t receive(cap_id *c, pointer message, size_t size, cap_id *transfer, size_t transfer_max, bool *can_wait){
	size_t len = 0, clen = 0;
	int me;
	bool found = false;
	ipc_mesg_t *finished = NULL;
	cap_id cap = *c;
	if(cap.id == 0){ // lets look for ANY data we can recv
		cap = ipc_find_data();
	}
	ipc_cap_object_t *ico = ipc_grab_object(cap, &me);
	*can_wait = (c->id == 0); // (another end could still appear)
	if(ico != NULL){
		if(ico->proc[!me] != NULL) *can_wait = true;
		ipc_mesg_t *im = ico->mesgs[me];
		if(im != NULL){
			found = true;
			len = (size > im->len - im->done) ? im->len - im->done : size;
			memcpy((void *)message, &im->data[im->done], len);
			im->done += len;
			clen = (transfer_max > im->clen - im->cdone) ? im->clen - im->cdone : transfer_max;
			memcpy(transfer, &im->caps[im->cdone], clen * sizeof(cap_id));
			im->cdone += clen;
			if(im->done == im->len){
				ico->mesgs[me] = im->next;
				ico->waiting[me] -= mesg_size(im->len, im->clen);
				finished = im;
			}
		}else if(c->id == 0 && has_news(ico, me)){ // it's from this cap, but there's no message
			ico->told[me] = true;
			found = true;
		}
		lock_release(&ico->lock);
	}else if(ipc_check_process(cap, c->id == 0, can_wait)){ // (there's no message, as if an end was gone)
		found = true;
	}
	if(finished != NULL){
		for(size_t i = finished->cdone; i < finished->clen; i++){
			cap_delete(running_proc(), finished->caps[i]);
		}
		mm_free((pointer)finished);
	}
	for(; clen < transfer_max; clen++){
		transfer[clen].id = 0;
	}
	if(found){
		*c = cap;
		*can_wait = false;
	}
	return len;
}

size_t ipc_recv(cap_id *cap, pointer message, size_t size, cap_id *transfer, size_t transfer_max, bool block){
	process_t *p = running_proc();
	while(true){
		bool can_wait;
		u32 wakes = p->ipc_wakes;
		size_t len = receive(cap, message, size, transfer, transfer_max, &can_wait);
		if(!block || !can_wait || p->killed){
			return len;
		}
		lock_queues();
		if(p->ipc_wakes == wakes){
			wait_on_locked(&p->ipc_queue);
		}else{ // there's something new since we looked
			unlock_queues();
		}
	}
}

size_t ipc_send(cap_id *cap, pointer message, size_t size, cap_id *transfer, size_t transfer_max){
	return ipc_reply(*cap, message, size, transfer, transfer_max) ? ipc_recv(cap, message, size, transfer, transfer_max, true) : 0;
}
