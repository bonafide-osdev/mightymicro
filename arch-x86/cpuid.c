//              ---- cpuid.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

#define EFLAGS_ID (1 << 21) // can be changed if there's a cpuid instruction

static pointer read_eflags(void){
	pointer result;
	__asm__ volatile("pushf; pop %0" : "=r"(result));
	return result;
}

static void write_eflags(pointer u){
	__asm__ volatile("push %0; popf" : : "r"(u) : "cc");
}

static bool check_cpuid(void){
	pointer orig_eflags = read_eflags();
	write_eflags(orig_eflags ^ EFLAGS_ID);
	bool found = ((read_eflags() ^ orig_eflags) & EFLAGS_ID) != 0;
	write_eflags(orig_eflags);
	return found;
}

// Does the processor have the feature that's bit 'id' of edx ?
bool cpuid_check_flag(u8 id){
	u32 eax = 1, ebx, ecx, edx;
	if(!check_cpuid()){
		return false;
	}
	__asm__ volatile("cpuid" : "+a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx));
	return (edx & (1u << id)) != 0;
}

// and one of those that AMD added ?
bool cpuid_check_extended_flag(u8 id){
	u32 eax = 0x80000000, ebx, ecx, edx;
	if(!check_cpuid()){
		return false;
	}
	__asm__ volatile("cpuid" : "+a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx));
	if(eax < 0x80000001){ // (the last one it has)
		return false;
	}
	eax = 0x80000001;
	__asm__ volatile("cpuid" : "+a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx));
	return (edx & (1u << id)) != 0;
}

// ---- For random numbers (see random/main.c) ----

static bool has_counter = false;

// (it's ready at once if the processor has its own)
void cpuid_random_init(void){
	u32 eax = 1, ebx, ecx, edx, some[16];
	random_init();
	has_counter = cpuid_check_flag(4);
	if(!has_counter) return; // (so it hasn't got a newer thing either)
	__asm__ volatile("cpuid" : "+a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx));
	if(!(ecx & (1u << 30))) return;
	for(size_t i = 0; i < 16; i++){
		u8 ok = 0;
		for(int tries = 0; tries < 10 && !ok; tries++){
			__asm__ volatile("rdrand %0; setc %1" : "=r"(some[i]), "=qm"(ok) : : "cc");
		}
		if(!ok) return;
	}
	random_add(some, sizeof(some), 8 * sizeof(some));
}

static u64 counter(void){
	u32 low, high;
	__asm__ volatile("rdtsc" : "=a"(low), "=d"(high));
	return (u64)high << 32 | low;
}

// A device has interrupted
void cpuid_random_event(u8 irq){
	if(has_counter) random_event(irq, counter());
}

// And so has the clock
void cpuid_random_tick(void){
	if(has_counter) random_tick(counter());
}
