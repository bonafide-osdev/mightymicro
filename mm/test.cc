// Some tests for the MM code.

#include "bfos-all.h"
#include "testing/main.h"
#include "testing/memory.h"

// The numbers of tests we've run, and the number that
// succeeded and failed.
int tries, successes, failures;

define_system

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

// Allocate and free pieces of every size, over and over, and check that they don't
// overlap, that they're aligned and that all of the memory comes back.
static test_result small_pieces(size_t expected) {
	const size_t count = 300;
	pointer pieces[count] = { 0 };
	size_t sizes[count] = { 0 };
	unsigned seed = 1;
	for (size_t i = 0; i < 50000; i++) {
		seed = seed * 1103515245 + 12345;
		size_t n = (seed >> 16) % count;
		if (pieces[n]) {
			for (size_t j = 0; j < sizes[n]; j++)
				if (((u8 *)pieces[n])[j] != (u8)n) fail("something else wrote to piece " << n);
			mm_free(pieces[n]);
			pieces[n] = 0;
		} else {
			sizes[n] = (seed >> 8) % 2100 + 1;
			pieces[n] = mm_malloc(sizes[n]);
			if (!pieces[n]) fail("no room for a piece of 0x" << std::hex << sizes[n]);
			if (pieces[n] % 16 != 0) fail("a piece at 0x" << std::hex << pieces[n] << " isn't aligned");
			memset((void *)pieces[n], (int)n, sizes[n]);
		}
	}
	for (size_t n = 0; n < count; n++)
		if (pieces[n]) mm_free(pieces[n]);
	// (it keeps a page of each size)
	size_t total;
	full_alloc(4096, total);
	if (total + 14 * 4096 < expected) fail("only 0x" << std::hex << total << " of 0x" << expected << " came back");
	return true;
}

// Change the size of a piece, and check that what's in it stays there.
static test_result reallocate() {
	pointer p = mm_malloc(1);
	*(u8 *)p = 0x5A;
	for (size_t size = 2; size < 20000; size *= 3) {
		p = mm_realloc(p, size);
		if (!p) fail("no room for 0x" << std::hex << size);
		if (*(u8 *)p != 0x5A) fail("it lost what was there, at size 0x" << std::hex << size);
	}
	mm_free(p);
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

	sys_init(4194304, 4194304, 1048576);
	test("Reinitialising MM", mm_init());
	size_t total;
	full_alloc(4096, total);
	sys_done();

	sys_init(4194304, 4194304, 1048576);
	test("Reinitialising MM", mm_init());
	test("Changing the size of memory", reallocate());
	test("Allocating small pieces", small_pieces(total));
	sys_done();

	return report_results();
}
