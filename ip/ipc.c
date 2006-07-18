//              ---- ipc.c ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

// (with what mm_malloc adds, a page)
#define IPC_BUFFER 4080

bool ipc_init(void){
	return true;
}

ipc_cap_object_t *ipc_object_create(cap_id caps[2], process_t *proc[2]){
	ipc_cap_object_t *ico = (ipc_cap_object_t *)mm_malloc(sizeof(ipc_cap_object_t));
	if(ico == NULL){
		return NULL;
	}
	lock_init(&ico->lock);
	for(int i = 0; i < 2; i++){
		ico->buffer[i] = (void *)mm_malloc(IPC_BUFFER);
		ico->buff_size[i] = 0; // nothing is used yet
		ico->buff_msize[i] = IPC_BUFFER;
		ico->proc[i] = proc[i];
		ico->thread[i] = NULL;
		ico->cap[i] = caps[i];
	}
	if(ico->buffer[0] == NULL || ico->buffer[1] == NULL){
		for(int i = 0; i < 2; i++){
			if(ico->buffer[i] != NULL){
				mm_free((pointer)ico->buffer[i]);
			}
		}
		mm_free((pointer)ico);
		return NULL;
	}
	return ico;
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

void ipc_object_close(ipc_cap_object_t *ico, int side){
	while(lock_grab(&ico->lock)) wait();
	ico->proc[side] = NULL;
	ico->thread[side] = NULL;
	ico->buff_size[side] = 0; // (what it sent can still be received)
	if(ico->proc[!side] == NULL){
		mm_free((pointer)ico->buffer[0]);
		mm_free((pointer)ico->buffer[1]);
		mm_free((pointer)ico);
		return;
	}
	lock_release(&ico->lock);
}

// The object of one of our ipc caps, locked, and which end we are. NULL if it
// isn't a cap for this
static ipc_cap_object_t *ipc_grab_object(cap_id cap, int *me){
	process_t *p = running_proc();
	ipc_cap_object_t *ico = NULL;
	while(lock_grab(&p->caps->l)) wait();
	cap_t *c = cap_find(p, cap);
	if(c != NULL && c->kernel.type == ipc_cap_t){
		ico = c->info.ico;
		while(lock_grab(&ico->lock)) wait();
		*me = ipc_object_end(ico, p, cap);
	}
	lock_release(&p->caps->l);
	return ico;
}

bool ipc_reply(cap_id cap, pointer out, size_t sout){
	int me;
	ipc_cap_object_t *ico = ipc_grab_object(cap, &me);
	if(ico == NULL){
		debug_printf("ipc_reply: 0x%x isn't an ipc cap\n", cap.id);
		return false;
	}
	int other = !me;
	bool sent = false;
	// (not if it's gone, or it wont fit)
	if(ico->proc[other] != NULL && sout != 0 && sout <= ico->buff_msize[other] - ico->buff_size[other]){
		// after what's already waiting
		memcpy((u8 *)ico->buffer[other] + ico->buff_size[other], (void *)out, sout);
		ico->buff_size[other] += sout;
		sent = true;
	}
	lock_release(&ico->lock);
	return sent;
}

// The first of our caps that has something to receive, or 0
static cap_id ipc_find_data(void){
	process_t *p = running_proc();
	cap_id found = { 0 };
	while(lock_grab(&p->caps->l)) wait();
	for(u32 i = 0; i < p->caps->size && found.id == 0; i++){
		cap_t *c = &p->caps->table[i];
		if(c->kernel.type == ipc_cap_t && c->info.ico->buff_size[ipc_object_end(c->info.ico, p, c->id)] > 0){
			found = c->id;
		}
	}
	lock_release(&p->caps->l);
	return found;
}

size_t ipc_recv(cap_id *c, pointer in, size_t sin, bool block){
	(void)block; // (should pause and wait for this ipc object)
	int me;
	cap_id cap = *c;
	if(cap.id == 0){ // dont know what cap they wanna recv from
		cap = ipc_find_data();
	}
	ipc_cap_object_t *ico = ipc_grab_object(cap, &me);
	if(ico == NULL){
		return 0;
	}
	u8 *data = ico->buffer[me];
	size_t len = (sin > ico->buff_size[me]) ? ico->buff_size[me] : sin;
	if(len > 0){
		memcpy((void *)in, data, len);
		ico->buff_size[me] -= len;
		memmove(data, data + len, ico->buff_size[me]); // move the rest to the front
		*c = cap;
	}
	lock_release(&ico->lock);
	return len;
}

size_t ipc_send(cap_id *cap, pointer message, size_t size){
	return ipc_reply(*cap, message, size) ? ipc_recv(cap, message, size, true) : 0;
}
