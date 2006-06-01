//              ---- ipc.c ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

// (not whole pages: they'd be mm_valloc's)
#define IPC_BUFFER 4088

ipc_cap_object_t *ipc_object_create(cap_id caps[2], process_t *proc[2]){
	ipc_cap_object_t *ico = (ipc_cap_object_t *)mm_malloc(sizeof(ipc_cap_object_t));
	if(ico == NULL){
		return NULL;
	}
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
	ico->proc[side] = NULL;
	ico->thread[side] = NULL;
	ico->buff_size[side] = 0; // (what it sent can still be received)
	if(ico->proc[!side] == NULL){
		mm_free((pointer)ico->buffer[0]);
		mm_free((pointer)ico->buffer[1]);
		mm_free((pointer)ico);
	}
}
