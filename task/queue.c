//              ---- queue.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

// It should be possible to make a lock-free implementation,
// but never mind for the moment.
static lock_t queue_lock;

void lock_queues(void) {
	lock_grab(&queue_lock);
}

void unlock_queues(void) {
	lock_release(&queue_lock);
}

bool queues_init(void){
	lock_init(&queue_lock);
	return true;
}

//
// We represent a queue as a leftist heap. This is a tree
// where:
// * The children of a leftist heap are leftist heaps too.
// * The priority of the parent is less (i.e. higher priority)
//   than either of the children. So the highest-priority thread
//   will be at the top of the heap.
// * The null path length of the left node is at least the
//   null path length of the right node, where the null path length
//   is the smallest depth which has a NULL node.
//   The idea is that the null path length of the right node
//   will be O(log n).
//
// See http://www.brpreiss.com/books/opus4/html/page362.html,
// which explains the merging algorithm.
//
// The priority is a 64-bit value. The top half is the
// priority, and the bottom half are an ID which
// we increment for every queue operation.
// The result is that of two threads with the same
// enum proc_priority, the one that was added to the queue earlier
// will be chosen first.
//
// The nodes of the min-heap are stored in the threads, and the
// queue_t itself is a pointer to a thread.
//

// This is the ID.
static atomic_t queue_id;

#define min(a, b, compare) ((a compare) < (b compare) ? (a) : (b))
#define max(a, b, compare) ((a compare) >= (b compare) ? (a) : (b))

// Return the null path length of a heap, which might be NULL.
static unsigned null_path_length(queue_entry_t * q) {
	if (q) return q->null_path_length;
	else return 0;
}

// Merge two heaps into one.
static queue_entry_t * merge_heaps(queue_entry_t * q1, queue_entry_t * q2)
{
	// See http://www.brpreiss.com/books/opus4/html/page362.html.
	
	if (!q1)
		return q2;
	else if (!q2)
		return q1;
		
	// Find out which heap has a numerically smaller
	// (i.e. higher) priority.
	queue_entry_t * min_node = min(q1, q2, ->priority.scalar);
	queue_entry_t * max_node = max(q1, q2, ->priority.scalar);
	
	// We merge the bigger heap with the right child of the smaller heap.
	min_node->right = merge_heaps(min_node->right, max_node);
	if (min_node->right) {
		min_node->right->parent = min_node;
		min_node->right->queue = 0;
	}
	
	// min_node->left and min_node->right will now be leftist,
	// but min_node->right might be deeper than min_node->left,
	// so min_node might not be leftist. We fix that here,
	// by maybe swapping them.
	if (null_path_length(min_node->left) < null_path_length(min_node->right)) {
		queue_entry_t * temp = min_node->left;
		min_node->left = min_node->right;
		min_node->right = temp;
	}

	// Now we have to update the null path length.
	min_node->null_path_length = null_path_length(min_node->right) + 1;
	
	return min_node;
}

thread_t * pick_thread(queue_t * from)
{
	lock_queues();
	
	// Find the minimum of the heap.
	queue_entry_t * result = from->heap;
	
	// Take the bits we have left and turn them back into a heap.
	if (result) {
		from->heap = merge_heaps(result->left, result->right);
		if (from->heap) {
			from->heap->parent = 0;
			from->heap->queue = from;
		}
		// Turn the minimum into a single-element heap.
		result->left = 0;
		result->right = 0;
		result->parent = 0;
		result->queue = 0;
		result->null_path_length = 1;
	} else
		from->heap = 0;
	
	unlock_queues();
	return (thread_t *)result;
}

// Add a thread, using thread->entry.priority as the priority.
void primitive_add_thread(thread_t * thread, queue_t * to)
{
	lock_queues();
	
	// Our thread is already a single-element heap,
	// so merge it with the queue.
	assert(!thread->entry.left && !thread->entry.right && !thread->entry.parent);
	
	to->heap = merge_heaps(to->heap, &thread->entry);
	if (to->heap) {
		to->heap->parent = 0;
		to->heap->queue = to;
	}
	unlock_queues();
}

union queue_priority make_priority(u32 priority)
{
	union queue_priority result;
	result.fields.priority = priority;
	result.fields.id = atomic_add_old(&queue_id, 1);
	return result;
}

void add_thread_with_priority(thread_t * thread, queue_t * to,
	u32 priority)
{
	thread->entry.priority = make_priority(priority);
	primitive_add_thread(thread, to);
}

void add_thread(thread_t * thread, queue_t * to)
{
	add_thread_with_priority(thread, to, thread->process->priority);
}

void unqueue_thread(thread_t * thread)
{
	lock_queues();

	queue_entry_t * this = &thread->entry;
	queue_entry_t * parent = this->parent;
	
	// We're going to merge our children into one heap,
	// and then change our parent to point at our children
	// instead of us.

	queue_entry_t * children =
		merge_heaps(this->left, this->right);
		
	// Our children should have the same parent as we did now.
	if (children) {
		children->parent = parent;
		children->queue = this->queue;
	}
	
	// Now change our parent.
	if (parent) {
		if (parent->left == this)
			parent->left = children;
		else
			parent->right = children;
	} else if (this->queue)
		this->queue->heap = children;
		
	// We have a bit of work to do to maintain the invariant...
	// * The parent's null_path_length might now be wrong,
	//   since its children have changed.
	// * The parent's left and right pointers might need swapping.
	// We need to go up to the root fixing this.
	while(parent) {
		if (null_path_length(parent->left) < null_path_length(parent->right))
		{
			// Swap left and right around.
			queue_entry_t * t = parent->left;
			parent->left = parent->right;
			parent->right = t;
		}
		// Fix the null path length.
		parent->null_path_length = null_path_length(parent->right) + 1;
		parent = parent->parent;
	}
	
	// Also, we have to turn the thread back into a 1-element heap.
	this->left = 0;
	this->right = 0;
	this->parent = 0;
	this->queue = 0;
	this->null_path_length = 1;
	
	unlock_queues();
}

// Check that a queue is valid. (test.cc has more)
static void check_queue_invariant(queue_entry_t * entry, queue_entry_t * parent,
	queue_t * parent_queue)
{
	(void)parent_queue; // (assert can be nothing)
	if (!entry) return;

	// The parent comes first.
	if (parent)
		assert(entry->priority.scalar >= parent->priority.scalar);

	check_queue_invariant(entry->left, entry, NULL);
	check_queue_invariant(entry->right, entry, NULL);

	assert(null_path_length(entry->left) >= null_path_length(entry->right));
	assert(null_path_length(entry->right) + 1 == null_path_length(entry));

	assert(entry->parent == parent);
	assert(entry->queue == parent_queue);
}

void check_queue(queue_t * queue)
{
	check_queue_invariant(queue->heap, NULL, queue);
}
