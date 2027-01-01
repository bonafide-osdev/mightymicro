//
// Tests for random numbers.
// SPDX-FileCopyrightText: 2027 Scott Parlane
// SPDX-License-Identifier: GPL-3.0-only
//

#include "bfos-all.h"
#include "testing/main.h"
#include <cstdlib>
#include <cstring>

int tries, successes, failures;

define_system

#include "main.c" // (the hash isn't for anything else)

static std::string hash_of(const std::string &data) {
	struct hash h;
	u8 result[HASH_SIZE];
	char text[2 * HASH_SIZE + 1];
	hash_start(&h);
	hash_add(&h, data.data(), data.size());
	hash_finish(&h, result);
	for (size_t i = 0; i < HASH_SIZE; i++) snprintf(text + 2 * i, 3, "%02x", result[i]);
	return text;
}

static void start_again() {
	random_init();
	memset(key, 0, sizeof(key));
	memset(sources, 0, sizeof(sources));
	tick_at = tick_length = 0;
	ready = false;
}

// There's a tick every TICK, and a device some time after the last one
#define TICK 10000000
static void device(u8 source, u64 ticks, u64 after) {
	random_tick((ticks + 1) * TICK);
	random_tick((ticks + 2) * TICK);
	random_event(source, (ticks + 2) * TICK + after);
}

static test_result has_some(size_t size = HASH_SIZE) {
	static u8 before[RANDOM_MAX], now[RANDOM_MAX];
	if (!random_bytes(now, size)) return false;
	if (memcmp(before, now, size) == 0) fail("they're the same as before");
	memcpy(before, now, size);
	return true;
}

static test_result has_none() {
	u8 bytes[HASH_SIZE] = { 0 };
	if (random_bytes(bytes, sizeof(bytes))) fail("there were some");
	for (u8 b : bytes) if (b != 0) fail("it changed them");
	return true;
}

int main() {
	print_banner("random numbers");
	// (what FIPS 180-4's examples have)
	test("The hash of nothing", hash_of("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
	test("One block", hash_of("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
	test("Two blocks", hash_of("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
		"248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
	test("A million letters", hash_of(std::string(1000000, 'a')) ==
		"cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");

	start_again();
	test("None at first", has_none());
	for (u64 i = 0; i < 10000; i++) random_event(1, i * 1000000 + i % 2 * 500);
	test("None from a clock", has_none());
	for (u64 i = 0; i < 10000; i++) device(2, i * i, 5000 + i % 2 * 500);
	test("None if it always comes just after a tick", has_none());
	for (u64 i = 0; i < 10000; i++) device(3, i * i, (i % 2 == 0) ? 300 : TICK - 300);
	test("Or just before one, or just after", has_none());
	for (u64 i = 0; i < ENOUGH / EACH + 1; i++) device(4, i * i, i % 9 * 1000000);
	test("None from a bit too few", has_none());
	device(4, 1, 1234567);
	test("Some from enough", has_some());
	test("And more", has_some(RANDOM_MAX));

	start_again();
	random_add("x", 1, ENOUGH - 1);
	test("None from nearly enough", has_none());
	random_add("x", 1, ~0u);
	test("Some from more than enough", has_some());
	return report_results();
}
