//              ---- queue.c ----
// this source code (making up part the NPM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

static queue_t thread_q;
static queue_t sleep_q;

bool queues_init(void){
	thread_q.heap = 0;
	sleep_q.heap = 0;
	return true;
}

// It should be possible to make a lock-free implementation,
// but never mind for the moment.
static lock_t queue_lock;

//
// We represent a queue as a min-heap. This is a binary tree
// where the priority of the parent is less (i.e. higher priority)
// than either of the children. (So the highest-priority thread
// will always be at the top of the heap.)
//
// The priority is a 64-bit value. The top 3 bits are the
// enum proc_priority, and the bottom 61 bits are an ID which
// we increment for every queue operation.
// The result is that of two threads with the same
// enum proc_priority, the one that was added to the queue earlier
// will be chosen first.
//
// In each node we keep the depth of that part of the tree.
// We keep as an invariant that 0 <= depth(right) - depth(left) <= 1.
// This should keep the heap fairly balanced.
//
// The nodes of the min-heap are stored in the threads, and the
// queue_t itself is a pointer to a thread.
//

// This is the ID.
static unsigned long long queue_id;

#define min(a, b, compare) ((a compare) < (b compare) ? (a) : (b))
#define max(a, b, compare) ((a compare) >= (b compare) ? (a) : (b))

// Return the depth of a heap, which might be NULL.
static unsigned depth(queue_entry_t * q) {
	if (q) return q->depth;
	else return 0;
}

// Merge two heaps into one.
static queue_entry_t * merge_heaps(queue_entry_t * q1, queue_entry_t * q2)
{
	if (!q1)
		return q2;
	else if (!q2)
		return q1;
		
	// The top of the new heap must be the minimum of the top of q1 and q2.
	// If we choose the top of e.g. q1, we'll be left with two separate
	// heaps q1->left and q1->right, which we'll need to merge.
	queue_entry_t * min_node = min(q1, q2, ->priority.scalar);
	queue_entry_t * max_node = max(q1, q2, ->priority.scalar);
	// The new left and right nodes of min_node.
	min_node->left = merge_heaps(min_node->left, min_node->right);
	min_node->right = max_node;
	min_node->depth = max(depth(min_node->left), depth(min_node->right),) + 1;
	
	// FIXME: need to balance the heap if necessary.
	
	return min_node;
}

thread_t * remove_thread(queue_t * from)
{
	while(grab_lock(&queue_lock));
	
	// Find the minimum of the heap.
	queue_entry_t * result = from->heap;
	
	// Take the bits we have left and turn them back into a heap.
	if (result)
		from->heap = merge_heaps(result->left, result->right);
	else
		from->heap = 0;
	
	release_lock(&queue_lock);
	return (thread_t *)result;
}

void add_thread_with_priority_and_id(thread_t * thread, queue_t * to,
	union queue_priority priority)
{
	while(grab_lock(&queue_lock));
	
	// Pretend that our thread is a single-element heap,
	// and then merge it with the queue.
	thread->entry.depth = 1;
	thread->entry.left = 0;
	thread->entry.right = 0;
	thread->entry.priority = priority;
	
	to->heap = merge_heaps(to->heap, &thread->entry);
	release_lock(&queue_lock);
}

void add_thread_with_priority(thread_t * thread, queue_t * to,
	enum proc_priority priority)
{
	while(grab_lock(&queue_lock));
	unsigned long long id = queue_id++;
	release_lock(&queue_lock);

	union queue_priority p;
	p.fields.priority = priority;
	p.fields.id = id;
	add_thread_with_priority_and_id(thread, to, p);
}

void add_thread(thread_t * thread, queue_t * to)
{
	add_thread_with_priority(thread, to, thread->process->priority);
}

void sleep_thread(thread_t * thread, unsigned long long time)
{
	union queue_priority priority;
	priority.scalar = time;
	add_thread_with_priority_and_id(thread, &sleep_q, priority);
}

void sched_tick(void){ // one tick goes by
	// Wake up any sleeping threads which need waking up.
	
	// We take things off the queue until we reach one which
	// shouldn't be woken up yet.
	thread_t * thread;
	while ((thread = remove_thread(&sleep_q)) &&
		thread->entry.priority.scalar <= (unsigned long long)get_time())
			add_thread(thread, &thread_q);
			
	if (thread)
		// This one shouldn't be woken up yet.
		sleep_thread(thread, thread->entry.priority.scalar);
}
