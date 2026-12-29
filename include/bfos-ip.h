//              ---- bfos-ip.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#define IPC_SIZE 16384 // how much memory the messages waiting for an end can use

// A message that's waiting to be received
typedef struct ipc_mesg_s {
	size_t len; // length of data
	size_t clen; // how many caps (if any) are included ?
	size_t done, cdone; // how much of them has been received
	struct ipc_mesg_s *next; // next mesg (if any)
	u32 order; // when it was sent (see next_order)
	cap_id *caps; // list of caps, whose ids are the receiver's already (after the data)
	u8 data[];
} ipc_mesg_t;

// What the caps at both ends of an ipc connection share. End i is gone (its
// cap was deleted) when proc[i] is NULL
typedef struct ipc_cap_object_s {
	ipc_mesg_t *mesgs[2]; // one message queue for each end
	size_t waiting[2]; // how much memory each queue uses
	struct process_s *proc[2]; // which 2 processes use this object
	cap_id cap[2]; // what the capid's are in each process
	bool told[2]; // has it been told that the other end's gone ?
	u32 gone_order; // when an end went
	lock_t lock; // (grab an end's cap table first, so that it isn't freed meanwhile)
} ipc_cap_object_t;

// What the caps at both ends of some shared memory share. End i is gone (its cap
// was deleted) when proc[i] is NULL
typedef struct ipmm_cap_object_s {
	pointer block; // where it is (in both processes)
	size_t block_size;
	mem_region *region; // (it's in both of their address spaces)
	struct process_s *proc[2]; // which 2 processes use this object
	cap_id cap[2]; // what the capid's are in each process
	lock_t lock;
} ipmm_cap_object_t;

__BEGINC
// (these are NULL if there's no memory for one)
ipc_cap_object_t *ipc_object_create(cap_id caps[2], struct process_s *proc[2]);
ipmm_cap_object_t *ipmm_object_create(cap_id caps[2], struct process_s *proc[2], size_t size);

// There's something new for this process's threads that are waiting in ipc_recv
// (a message, or that an end is gone): they look again
void ipc_wake(struct process_s *p);
// A process has ended: whoever has a cap for it gets that as they would a closed connection
void ipc_process_ended(struct process_s *p);

// Which end of it a process's cap is, or -1
int ipc_object_end(ipc_cap_object_t *ico, struct process_s *p, cap_id cap);
// An end's cap is gone (and its cap table is locked). It's freed when they both
// are. Returns the messages that were waiting for that end, to be freed: it
// owns the caps in them (from cdone on)
ipc_mesg_t *ipc_object_close(ipc_cap_object_t *ico, int side);

// Are there caps in the messages waiting for this end ?
bool ipc_object_has_caps(ipc_cap_object_t *ico, int side);

// Send a message, and give the other end transfer_max caps with it (transfer
// can be NULL if there are none). false if the other end is gone, or has no
// room for it
bool ipc_reply(cap_id cap, pointer message, size_t size, cap_id *transfer, size_t transfer_max);
// Receive a message (or up to size bytes of it: the rest is for the next time)
// from cap, or if it's 0, from any cap: it's set to which. The caps that came
// with it go in transfer, which is filled up with 0s: any more are destroyed
// when all of the message is received. Returns its size, or 0 if there isn't one
// (with block, it waits for one, unless cap can't get any more). A process's cap never has
// one, but it's the same: that's when it ends
size_t ipc_recv(cap_id *cap, pointer message, size_t size, cap_id *transfer, size_t transfer_max, bool block);
// Send a message, and get the answer in its place
size_t ipc_send(cap_id *cap, pointer message, size_t size, cap_id *transfer, size_t transfer_max);

// An end's cap is gone, so that process can't use the memory now. It's freed when
// they both are
void ipmm_object_close(ipmm_cap_object_t *imo, struct process_s *p, cap_id cap);

// Shared memory. (The addresses are of where to put each detail: endian is a bool,
// for if the other end's a machine that stores numbers the other way around)
bool ipmm_details(cap_id cap, pointer address, pointer size, pointer endian);
bool ipmm_update(cap_id cap);

bool ip_init(void);
bool ipc_init(void);
bool ipmm_init(void);
__ENDC
