//
// Tests for the queue implementation.
//

#include "bfos-all.h"
#include "testing/main.h"
#include <vector>
#include <algorithm>
#include <cstdlib>

int tries, successes, failures;

define_system

static unsigned null_path_length(queue_entry_t * q) {
	if (q) return q->null_path_length;
	else return 0;
}

// Test that a heap is valid.
// It must be a leftist heap with parent/queue pointers.
static test_result is_valid(queue_entry_t* q, queue_t* queue, queue_entry_t* parent,
	unsigned long long min)
{
	if (!q) return true;
	// min is the value of the parent node.
	// It mustn't be bigger than ours, otherwise this isn't a heap.
	if (q->priority.scalar < min)
		fail("parent has priority " << min <<
			" but child has priority " << q->priority.scalar);
	
	// The left and right children must be valid,
	// with elements no bigger than ours.
	test_result sl = is_valid(q->left, 0, q, q->priority.scalar);
	test_result sr = is_valid(q->right, 0, q, q->priority.scalar);
	if (!sl) return sl;
	if (!sr) return sr;

	// The null path length of this node must be valid.
	if (null_path_length(q->right) + 1 != null_path_length(q))
		fail("parent has null path length " << null_path_length(q) <<
			" but right has null path length " << null_path_length(q->right));
			
	// The left node must have a longer length that the right.
	if (null_path_length(q->left) < null_path_length(q->right))
		fail("left has null path length " << null_path_length(q->left) <<
			" but right has null path length " << null_path_length(q->right));
			
	// The parent and queue links must be correct.
	if (q->parent != parent)
		fail("invalid parent pointer");
	if (q->queue != queue)
		fail("invalid queue pointer");
			
	return true;
}
static test_result is_valid(queue_t* q) { return is_valid(q->heap, q, 0, 0); }

// We allocate threads at runtime, and free all of them in one go.
// This is the list of threads we've allocated.
static std::vector<thread_t *> threads_allocated;

// Allocate a new thread.
static thread_t * new_thread() {
	thread_t * t = new thread_t;
	t->entry.left = 0;
	t->entry.right = 0;
	t->entry.parent = 0;
	t->entry.queue = 0;
	t->entry.null_path_length = 1;
	threads_allocated.push_back(t);
	return t;
}

// Free all the threads.
static void free_threads() {
	for (std::vector<thread_t *>::iterator i = threads_allocated.begin();
		i != threads_allocated.end(); ++i)
			delete *i;
	threads_allocated.clear();
}

// An RAII thingy for freeing threads.
struct thread_freer { thread_freer() { } ~thread_freer() { free_threads(); } };

static test_result do_lots_of_scheduling(int total, int count) {
	thread_freer freer;
	std::greater<unsigned long long> comp;

	std::srand(0);
	// Keep a list of the thread priorities that should be in the
	// queue at any time.
	std::vector<unsigned long long> priorities;
	queue_t queue;
	queue.heap = 0;
	
	// Introduce some threads.
	for (int i = 0; i < count; i++) {
		thread_t * t = new_thread();
		t->entry.priority.scalar = rand();
		priorities.push_back(t->entry.priority.scalar);
		test_result valid_heap = is_valid(&queue);
		if (!valid_heap) return valid_heap;
		primitive_add_thread(t, &queue);
	}
	
	// We're going to use the STL's heap to check that our heap is
	// working properly.
	std::make_heap(priorities.begin(), priorities.end(), comp);
	
	while(total > 0) {
		total--;
		
		// Pick a thread off the heap and check it's right.
		test_result valid_heap = is_valid(&queue);
		if (!valid_heap) return valid_heap;
		thread_t * t = pick_thread(&queue);
		if (t->entry.priority.scalar != priorities[0])
			fail("expected priority " << priorities[0] <<
				" but got priority " << t->entry.priority.scalar);
		
		std::pop_heap(priorities.begin(), priorities.end(), comp);
		priorities.pop_back();
		
		// Put a thread on the heap and immediately delete it.
		t = new_thread();
		t->entry.priority.scalar = rand();
		primitive_add_thread(t, &queue);

		valid_heap = is_valid(&queue);
		if (!valid_heap) return valid_heap;
		
		unqueue_thread(t);
		valid_heap = is_valid(&queue);
		if (!valid_heap) return valid_heap;
		
		if (total >= count) {
			// Put a new thread on the heap.
			t = new_thread();
			t->entry.priority.scalar = rand();
			priorities.push_back(t->entry.priority.scalar);
			std::push_heap(priorities.begin(), priorities.end(), comp);
			primitive_add_thread(t, &queue);
		}
	}
	
	if (priorities.size() != 0)
		fail("expected priorities to be empty");

	test_result valid_heap = is_valid(&queue);
	if (!valid_heap) return valid_heap;

	if (pick_thread(&queue))
		fail("expected queue to be empty");
	
	valid_heap = is_valid(&queue);
	if (!valid_heap) return valid_heap;

	return true;
}

static test_result do_lots_of_unchecked_scheduling(
	const std::vector<thread_t *>& threads, int count)
{
	// Put lots of threads through a queue without checking anything.
	queue_t queue;
	queue.heap = 0;
	
	int i;
	int size = threads.size();
	for (i = 0; i < count; i++) {
		primitive_add_thread(threads[i], &queue);
	}
	
	std::cout << "depth is " << null_path_length(queue.heap) << "..." << std::flush;
	
	for (; i < size; i++) {
		pick_thread(&queue);
		primitive_add_thread(threads[i], &queue);
	}
	
	std::cout << "depth is " << null_path_length(queue.heap) << "..." << std::flush;
	
	while(pick_thread(&queue));
	return true;
}

static int test_queues() {
	print_banner("thread queues");
	
	test("Initialising queues", queues_init());
	
	test("Scheduling 10,000 threads with 1 thread in the queue at a time",
		do_lots_of_scheduling(10000, 1));
	test("Scheduling 10,000 threads with 10 threads in the queue at a time",
		do_lots_of_scheduling(10000, 10));
	test("Scheduling 10,000 threads with 100 threads in the queue at a time",
		do_lots_of_scheduling(10000, 100));
	test("Scheduling 10,000 threads with 1,000 threads in the queue at a time",
		do_lots_of_scheduling(10000, 1000));
		
	return report_results();
}

static int test_queues_unchecked() {
	print_banner("thread queues without checking");
	
	int thread_count = 1000000;
	
	std::vector<thread_t *> threads;
	srand(0);
	for (int i = 0; i < thread_count; i++) {
		thread_t * t = new_thread();
		t->entry.priority.scalar = rand();
		threads.push_back(t);
	}

	for (int i = 1; i < thread_count; i *= 10) {
		test("Scheduling " << thread_count << " threads with " << 
			i << (i == 1 ? " thread " : " threads ") <<
			"in the queue at a time",
			do_lots_of_unchecked_scheduling(threads, i));
	}

	free_threads();
	
	return report_results();
}
	
int main() {
	int failed = test_queues();
	return test_queues_unchecked() || failed;
}
