//              ---- bfos-cap.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

// Caps can be different types.
enum cap_type {
	// A process (can do things like setting priority)
	process_cap_t,
	// A thread (each thread gets automatically added into the processes cap list, threads are LOCAL-PROCESS-ONLY)
	thread_cap_t,
	// A memory region (at least it will be with the region MM)
	region_cap_t,
	// An IPC target
	ipc_cap_t,
	// An IPMM target
	ipmm_cap_t,
	// An all-purpose clone of another cap
	// (this is used for caps that don't know how to clone themselves,
	// like everything apart from IPC)
	clone_cap_t,
	// The null cap, might not need this
	null_cap_t,
	// An empty slot in the table
	free_cap_t,
	// A slot that has version 0xfff, so we can't reuse it safely
	// because there might still be old caps pointing at it
	dead_cap_t
};

typedef struct cap_s {
	atomic_t k_ref_count; // Number of references the kernel is holding
	                      // to this cap, can't be deleted while != 0.
	atomic_t k_write_count; // Is the kernel trying to change the cap?
	
	union { // Type-specific information
		struct ipc_cap_object_s *ico; // info about this cap (as an ipc object)

		struct ipmm_cap_object_s *imo; // info about this cap (as an ipmm object)

		// The index of next free cap in the table.
		struct { cap_id next; } free;

		// The process itself, or thread itself.
		struct process_s * process;
		struct thread_s * thread;
		struct {
			u32 netid; // the remotes machine id
			cap_id cid; // the cap_id that the remote kernel has in its rcaps table
		} remote;
	} info;
	struct {
		enum cap_type type; // What type of cap is this?
	} kernel;
	bool told; // (a process's) do they know that it's ended ?
	cap_id id; // the clients id for this cap;
} cap_t;

// An array of capabilities (one array per process)
typedef struct cap_table_s {
	cap_t * table;
	u32 size;
	cap_id first_free_cap;
	struct ipc_mesg_s *dropped; // messages for caps that are gone (see cap_delete)
	lock_t l;
} cap_table_t;

__BEGINC
// stuff used by syscalls.c
// Make an ipc or ipmm cap for us, and its other end for the process that cap
// is for. caps is a cap_id[2]: ours, then theirs. size is how much memory to
// share (ipmm)
bool cap_create_us(cap_id cap, pointer caps, enum cap_type type, size_t size);
// Give one of our caps (cap_donate) to the process that cap_to is for. Returns
// the id it has there: ours is gone
cap_id cap_move(cap_id cap_donate, cap_id cap_to);
bool cap_destroy(cap_id cap);
// Make a cap for p, and say which process or thread it's for (nothing can use it
// until then). 0: there's no memory
cap_id cap_create_empty(struct process_s *p, enum cap_type type);
void cap_fill(struct process_s *p, cap_id cap, void *object);
// The process that one of our caps is for (NULL if it isn't one). process_unuse it
struct process_s *cap_find_process(cap_id cap);

bool cap_init(void);
cap_table_t *cap_create_table(void);
cap_t *cap_create(enum cap_type type); // (for the running process)
cap_t *cap_create_p(struct process_s *p, enum cap_type type);
// A process's cap, or NULL if that isn't (or is no longer) one. (Lock its table
// first: making a cap can move it)
cap_t *cap_find(struct process_s *p, cap_id cap);
bool cap_delete(struct process_s *p, cap_id cap);
// When a process ends (and is dead), or one of its threads does
void cap_delete_all(struct process_s *p);
void cap_delete_thread(struct process_s *p, struct thread_s *t);
__ENDC
