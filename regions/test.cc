// Some tests for regions.

#include "bfos-all.h"
#include "testing/main.h"
#include "testing/memory.h"

// The numbers of tests we've run, and the number that
// succeeded and failed.
int tries, successes, failures;

define_system

#define USER_SIZE 0x4000000
#define check(expr) do { if (!(expr)) fail(#expr " isn't true"); } while (0)

// How many references a page has: ours, and what regions have
static u32 references(pointer page) {
	u32 count = mm_phys_reference(page);
	mm_phys_free(page);
	return count - 1;
}

// What the processor would have for an address (0: nothing)
static pointer hardware(mem_region *as, pointer virt) {
	mem_region *mr = as;
	for (u32 level = LEVELS; level > 1; level--) {
		size_t i = (virt / REGION_SPAN(level)) % REGION_ENTRIES;
		if (!mr->children[i]) return mr->table[i];
		if (mr->table[i] != arch_region_table(mr->children[i]->phys)) return 1;
		mr = mr->children[i];
	}
	return mr->table[(virt / PAGE_SIZE) % REGION_ENTRIES];
}

static test_result mapping() {
	mem_region *as = region_create_address_space();
	pointer page = mm_phys_alloc(), other = mm_phys_alloc(), at = system.u_virt_start + 5 * PAGE_SIZE;
	check(as && page && other);
	check(region_map(as, at, page, MR_WRITE | MR_NEW));
	check(references(page) == 2);
	check(region_used(as) == PAGE_SIZE);
	check(hardware(as, at) == arch_region_page(page, true, false));
	check(region_map(as, at, other, 0)); // (instead of that one)
	check(references(page) == 1 && references(other) == 2);
	check(hardware(as, at) == arch_region_page(other, false, true));
	check(!region_fault(as, at, true));
	region_unmap(as, at, 1);
	check(references(other) == 1 && region_used(as) == 0 && hardware(as, at) == 0);
	check(region_map(as, at, page, MR_NEW));
	region_free_address_space(as);
	check(references(page) == 1);
	mm_phys_free(page);
	mm_phys_free(other);
	return true;
}

static test_result faults() {
	mem_region *as = region_create_address_space();
	pointer at = system.u_virt_start + USER_SIZE - PAGE_SIZE;
	check(!region_fault(as, system.u_virt_stop, false));
	check(!region_fault(as, system.u_virt_start - 1, false));
	check(region_promise(as, at, 1, true) && mm_phys_promised() == 1);
	pointer page = region_grab(as, at + 123, true);
	check(mm_phys_promised() == 0);
	check(page && references(page) == 2);
	for (size_t i = 0; i < PAGE_SIZE; i++) check(((u8 *)page)[i] == 0);
	check(region_grab(as, at, false) == page);
	mm_phys_free(page);
	mm_phys_free(page);
	region_free_address_space(as);
	return true;
}

static test_result copy_on_write() {
	mem_region *a = region_create_address_space(), *b = region_create_address_space();
	pointer at = system.u_virt_start;
	check(region_promise(a, at, 1, true));
	pointer page = region_grab(a, at, true);
	memset((void *)page, 0x5A, PAGE_SIZE);
	check(region_map(b, at, page, MR_COW | MR_NEW));
	check(mm_phys_promised() == 1); // (for the copy)
	check(references(page) == 3);
	pointer read = region_grab(b, at, false);
	check(read == page);
	mm_phys_free(read);
	check(hardware(b, at) == arch_region_page(page, false, false));
	pointer copy = region_grab(b, at, true); // (it's written to)
	check(copy != page && references(page) == 2 && references(copy) == 2);
	check(mm_phys_promised() == 0);
	check(memcmp((void *)copy, (void *)page, PAGE_SIZE) == 0);
	check(hardware(b, at) == arch_region_page(copy, true, false));
	mm_phys_free(copy);
	// If it's the only one that has it when it's written to, there's nothing to copy
	check(region_map(b, at + PAGE_SIZE, page, MR_COW | MR_NEW));
	mm_phys_free(page);
	region_free_address_space(a);
	pointer same = region_grab(b, at + PAGE_SIZE, true);
	check(same == page && references(page) == 2 && mm_phys_promised() == 0);
	mm_phys_free(same);
	region_free_address_space(b);
	return true;
}

// What's promised is given back, whether or not it was used
static test_result promises() {
	mem_region *as = region_create_address_space();
	pointer at = system.u_virt_start;
	check(!region_promise(as, at, mm_phys_unused() + 1, true) && mm_phys_promised() == 0);
	check(region_promise(as, at, 10, true) && mm_phys_promised() == 10);
	check(region_fault(as, at, true) && region_fault(as, at + PAGE_SIZE, false) && mm_phys_promised() == 8);
	region_unmap(as, at, 5);
	check(mm_phys_promised() == 5 && region_used(as) == 0);
	check(region_promise(as, at, 5, false) && mm_phys_promised() == 5); // (only the tables)
	at += 20 * PAGE_SIZE; // (and some for later)
	check(region_promise(as, at, 3, false));
	region_later(as, at, 3);
	check(mm_phys_promised() == 5 && region_used(as) == 0);
	check(region_fault(as, at, true) && region_used(as) == PAGE_SIZE && mm_phys_promised() == 5);
	region_unmap(as, at, 1);
	region_unmap(as, at + PAGE_SIZE, 1);
	check(mm_phys_promised() == 5 && region_used(as) == 0);
	at += 20 * PAGE_SIZE;
	check(region_promise(as, at, 70, true) && mm_phys_promised() == 75); // (more than are unmapped at once)
	const u32 before = mm_phys_unused();
	for (int i = 0; i < 70; i++) check(i == 40 || region_fault(as, at + i * PAGE_SIZE, true));
	check(region_used(as) == 69 * PAGE_SIZE && mm_phys_promised() == 6 && mm_phys_unused() == before - 69);
	region_unmap(as, at, 70);
	check(region_used(as) == 0 && mm_phys_promised() == 5 && mm_phys_unused() == before);
	for (int i = 0; i < 70; i++) check(hardware(as, at + i * PAGE_SIZE) == 0);
	region_free_address_space(as);
	check(mm_phys_promised() == 0);
	return true;
}

static test_result sharing() {
	mem_region *a = region_create_address_space(), *b = region_create_address_space();
	mem_region *shared = region_create_shared(2);
	pointer at = (system.u_virt_start + SHARE_SIZE - 1) / SHARE_SIZE * SHARE_SIZE;
	check(a && b && shared);
	check(region_share(a, at, shared) && region_share(b, at, shared));
	check(shared->references == 3 && mm_phys_promised() == 2);
	check(!region_fault(a, at + 2 * PAGE_SIZE, true)); // (it isn't that big)
	pointer page = region_grab(a, at + PAGE_SIZE, true);
	check(region_grab(b, at + PAGE_SIZE, true) == page);
	mm_phys_free(page);
	region_free_address_space(a); // (b still has it)
	check(references(page) == 2 && region_used(b) == PAGE_SIZE);
	check(region_share(b, at, NULL));
	check(references(page) == 2 && region_used(b) == 0 && hardware(b, at) == 0);
	check(mm_phys_promised() == 1);
	region_release(shared);
	check(mm_phys_promised() == 0);
	check(references(page) == 1);
	mm_phys_free(page);
	region_free_address_space(b);
	return true;
}

// Use up the memory, and check that it's only refused
static test_result no_memory() {
	mem_region *as = region_create_address_space();
	pointer at = system.u_virt_start;
	size_t pages = 0;
	while (at < system.u_virt_stop && region_promise(as, at, 1, true) && region_fault(as, at, true)) {
		at += PAGE_SIZE;
		pages++;
	}
	check(at < system.u_virt_stop);
	check(region_used(as) == pages * PAGE_SIZE);
	check(!region_create_address_space());
	region_free_address_space(as);
	return true;
}

static size_t free_pages() {
	static pointer all[4096];
	size_t count = 0;
	while (count < 4096 && (all[count] = mm_valloc(PAGE_SIZE))) count++;
	for (size_t i = 0; i < count; i++) mm_free(all[i]);
	return count;
}

int main() {
	print_banner("regions");

	sys_init(4194304, 2097152, USER_SIZE);
	test("Initialising MM", mm_init());
	mm_free(mm_malloc(sizeof(mem_region))); // (the heap keeps a page for them)
	size_t before = free_pages();
	test("Mapping pages", mapping());
	test("Page faults", faults());
	test("Copy on write", copy_on_write());
	test("Promising memory", promises());
	test("Sharing memory", sharing());
	test("Running out of memory", no_memory());
	test("Checking that all of the memory came back", free_pages() == before);
	sys_done();

	return report_results();
}
