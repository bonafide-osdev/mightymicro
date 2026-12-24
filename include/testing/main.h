//
// Code for running tests on parts of the kernel.
//

#ifndef testing_main_h
#define testing_main_h

extern int tries, successes, failures;

// What the parts of the kernel being tested use
#define define_system \
	system_t system; \
	__thread cpu_t * my_cpu; \
	__thread atomic_t my_cpu_id; \
	void lock_stuck(lock_t *) { abort(); } // (a test that waits for ever has failed)

#define system we_dont_want_to_define_system
#include <iostream>
#undef system
#include <string>
#include <sstream>

// Test that expr is true.
// name can contain iostream << operators.
#define test(name, expr) do { \
		tries++; \
		std::cout << "* " << name << "..." << std::flush; \
		test_result __status = expr; \
		if (__status) successes++; else failures++; \
		std::cout << __status.get_description() << "." << std::endl; \
	} while(0)

// Fail, printing description out as a reason.
// description can contain iostream << operators.	
#define fail(description) do { \
		std::stringstream __stream; \
		__stream << description; \
		return test_result(false, __stream.str()); \
	} while(0)

// A test result.
// This will normally be a boolean, but can have a description.
struct test_result {
	test_result(bool b) : success(b), has_description(false) { }
	test_result(bool b, std::string reason) : success(b),
		has_description(true), description(reason) { }
	
	operator bool() { return success; }
	
	bool success;
	bool has_description;
	std::string description;
	
	std::string get_description() {
		std::string result = success ? "OK" : "failed";
		if (has_description) {
			result += ", ";
			result += description;
		}
		return result;
	}
};

// Print out a banner to say we're testing some part of the kernel.
static inline void print_banner(std::string name) {
	std::cout << "Testing " << name << "..." << std::endl;
}

// Print out the results of our tests,
// and return the exit code that main() should return.
static inline int report_results() {
	std::cout << std::endl <<
		"Ran " << tries << " tests, " << successes << " succeeded, " <<
		failures << " failed." << std::endl << std::endl;

	if (failures == 0)
		return 0;
	else
		return 1;	
}

#endif
