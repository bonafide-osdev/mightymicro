// Some tests for the MM code.

#include "bfos-all.h"
#define system we_dont_want_to_define_system
#include <iostream>
#undef system
#include <string>
#include <sstream>
#include <sys/mman.h>

using std::cout;
using std::flush;
using std::endl;
using std::string;
using std::stringstream;
using std::hex;

// The numbers of tests we've run, and the number that
// succeeded and failed.
static int tries, successes, failures;

// Test that expr is true.
// name can contain iostream << operators.
#define test(name, expr) do { \
		tries++; \
		cout << name << "..." << flush; \
		status __status = expr; \
		if (__status) successes++; else failures++; \
		cout << __status.get_description() << "." << endl; \
	} while(0)

// Fail, printing description out as a reason.
// description can contain iostream << operators.	
#define fail(description) do { \
		stringstream __stream; \
		__stream << description; \
		return status(false, __stream.str()); \
	} while(0)

// A test status.
// This will normally be a boolean, but can have a description.
struct status {
	status(bool b) : success(b), has_description(false) { }
	status(bool b, string reason) : success(b),
		has_description(true), description(reason) { }
	
	operator bool() { return success; }
	
	bool success;
	bool has_description;
	string description;
	
	string get_description() {
		string result = success ? "OK" : "failed";
		if (has_description) {
			result += ", ";
			result += description;
		}
		return result;
	}
};

system_t system;

// Pretend that we have some amount of memory in the system.
static void sys_init(size_t phys, size_t kernel, size_t user) {
	system.mem_size = phys;
	system.k_virt_start = (pointer)mmap(0, kernel,
		PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS,
		0, 0);
	system.k_virt_stop = system.k_virt_start + kernel;

	system.u_virt_start = (pointer)mmap(0, user,
		PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS,
		0, 0);
	system.u_virt_stop = system.u_virt_start + user;
}

// Free the system memory.
static void sys_done() {
	munmap((void *)system.k_virt_start,
		system.k_virt_stop - system.k_virt_start);
	munmap((void *)system.u_virt_start,
		system.u_virt_stop - system.u_virt_start);
}

// Allocate as much memory as we can, returning the amount we allocated.
static status full_alloc(size_t size, size_t& total) {
	total = 0;
	while (mm_valloc(size)) total += size;
	return true;
}

// Check that there's no free memory of some size.
static status check_full_alloc(size_t size) {
	while (size < 0x80000000) {
		pointer result = mm_valloc(size);
		if (result) fail("mm_valloc returned 0x" << hex << result << " for size 0x" << size);
		size *= 2;
	}
	return true;
}

int main() {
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

	cout << endl <<
		"Ran " << tries << " tests, " << successes << " succeeded, " <<
		failures << " failed." << endl;

	if (failures == 0)
		return 0;
	else
		return 1;	
}
