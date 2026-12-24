//              ---- bfos-lock.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

// Wait for a while
// (to wait for a lock to be released, for example).
static inline void long_wait(void) {
	int i;
	for (i = 0; i < 128; i++) __asm__ volatile("nop");
}

// Wait for a very small amount of time
// (to reduce bus contention, for example).
static inline void short_wait(void) {
	__asm__ volatile("pause");
}

// An atomic_t can be atomically incremented and so on.
typedef unsigned int atomic_t;
#define MAX_ATOMIC_T MAX_UNSIGNED

// Get the value of an atomic_t
// (atomically return *t).
static inline atomic_t atomic_read(volatile atomic_t * t) {
	atomic_t val = *t;
	__asm__ volatile("" : : : "memory"); // (nothing after this is done first)
	return val;
}

// Set the value of an atomic_t
// (atomically set *t = val).
static inline void atomic_write(volatile atomic_t * t, atomic_t val) {
	__asm__ volatile("" : : : "memory"); // (nothing before this is left until after)
	*t = val;
}

// Increase the value of an atomic_t and return the original value
// (atomically do atomic_t r = *t; *t += val; return r).
static inline atomic_t atomic_add_old(volatile atomic_t * t, atomic_t val) {
	__asm__ volatile("lock xaddl %0, %1" : "=r"(val), "+m"(*t) : "0"(val) : "cc", "memory");
	return val;
}

// Increase the value of an atomic_t and return the new value
// (atomically do *t += val; return *t).
static inline atomic_t atomic_add(volatile atomic_t * t, atomic_t val) {
	return atomic_add_old(t, val) + val;
}

// Decrease the value of an atomic_t
// (atomically do *t -= val; return *t).
static inline atomic_t atomic_sub(volatile atomic_t * t, atomic_t val) {
	return atomic_add(t, -val);
}

// Increment an atomic_t
// (atomically return ++(*t)).
static inline atomic_t atomic_inc(volatile atomic_t * t) {
	return atomic_add(t, 1);
}

// Decrement an atomic_t
// (atomically return --(*t)).
static inline atomic_t atomic_dec(volatile atomic_t * t) {
	return atomic_sub(t, 1);
}

// Atomically do
//   atomic_t r = *dest;
//   if (*dest == cmp)
//     *dest = src;
//   return r
// (this is 486-only).
static inline atomic_t compare_and_swap(volatile atomic_t * dest,
	atomic_t cmp, atomic_t src)
{
	atomic_t result;
	// If *dest == cmp, we'll end up with cmp in eax,
	// which is the old value of dest.
	// If *dest != cmp, *dest will go into eax.
	__asm__ volatile("lock cmpxchgl %2, %1" : "=a"(result), "+m"(*dest) :
		"r"(src), "0"(cmp) : "cc", "memory");
	return result;
}

// Atomic counters.
// You can atomically increment the counter and get its value, so you
// can use it to get unique IDs.

// Get a new ID without checking for overflow
// (some things can handle the counter overflowing).
static inline atomic_t unchecked_new_id(volatile atomic_t * c)
{
	return atomic_add_old(c, 1);
}

// Get a new ID and check for overflow.
// You should probably try to handle overflow instead of calling this
// if a user program could make the counter overflow in a reasonable time.
static inline atomic_t checked_new_id(volatile atomic_t * c)
{
	atomic_t result = unchecked_new_id(c);
	assert(result + 1 != 0);
	return result;
}

// Get a new ID, but don't use skip as an ID.
static inline atomic_t skip_new_id(volatile atomic_t * c, atomic_t skip) {
	atomic_t result;
	do {
		result = unchecked_new_id(c);
	} while (result == skip);
	return result;
}

// A recursive lock. Call lock_init before using it.
typedef struct lock_s {
	atomic_t holder; // a CPU id, or MAX_ATOMIC_T when it's not held
	atomic_t count; // how many times the holder has grabbed it
} lock_t;

static inline void lock_init(lock_t * l) {
	l->holder = MAX_ATOMIC_T;
	l->count = 0;
}

// A processor has waited for a lock for several seconds, so it never will be free. Say so, once
#define LOCK_STUCK (1u << 26) // (in long_waits)
__C void lock_stuck(lock_t * l);

static inline void lock_grab(lock_t * l) {
	unsigned waited = 0;
	// See if we already hold the lock first,
	// as compare_and_swap could be expensive.
	if (atomic_read(&l->holder) != my_cpu_id) {
		do {
			// Read the lock normally at first until it seems to be
			// free, to avoid contention on the bus.
			while (atomic_read(&l->holder) != MAX_ATOMIC_T) {
				long_wait();
				if (++waited == LOCK_STUCK) lock_stuck(l);
			}
			// It seems to be free. Try to grab it.
		} while (compare_and_swap(&l->holder, MAX_ATOMIC_T, my_cpu_id) != MAX_ATOMIC_T);
	}
	// (nobody else touches this while we hold it)
	l->count++;
}

static inline void lock_release(lock_t * l) {
	assert(atomic_read(&l->holder) == my_cpu_id);
	assert(l->count > 0);

	if (--l->count == 0)
		atomic_write(&l->holder, MAX_ATOMIC_T);
}
