// Some tests for the MM code.

#include "bfos-all.h"
#include "testing/main.h"
#include "testing/memory.h"

// The numbers of tests we've run, and the number that
// succeeded and failed.
int tries, successes, failures;

system_t system;

// Allocate as much memory as we can, returning the amount we allocated.
static test_result full_alloc(size_t size, size_t& total) {
	total = 0;
	while (mm_valloc(size)) total += size;
	return true;
}

// Check that there's no free memory of some size.
static test_result check_full_alloc(size_t size) {
	while (size < 0x80000000) {
		pointer result = mm_valloc(size);
		if (result) fail("mm_valloc returned 0x" << std::hex << result << " for size 0x" << size);
		size *= 2;
	}
	return true;
}

int main() {
	print_banner("the memory manager");

	// Allocate all memory, using two different block sizes,
	// and check we can use the same amount of memory both times.
	size_t total1, total2;

	sys_init(1048576, 1048576, 1048576);
	test("Initialising MM", mm_init());
	test("Allocating all memory in 4KB pages", full_alloc(4096, total1));
	test("Checking that all memory is full", check_full_alloc(4096));
	sys_done();
	
	sys_init(1048576, 1048576, 1048576);
	test("Reinitialising MM", mm_init());
	test("Allocating all memory in 8KB pages", full_alloc(8192, total2));
	test("Checking that all memory is full", check_full_alloc(8192));
	sys_done();
	
	test("Checking that free memory is independent of block size",
		total1 / 8192 == total2 / 8192);

	return report_results();
}
