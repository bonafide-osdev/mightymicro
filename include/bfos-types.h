//              ---- bfos-types.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#ifdef ARCH_linux
#include <stddef.h>
#include <time.h>
#endif

typedef __UINT8_TYPE__ u8;
typedef __UINT16_TYPE__ u16;
typedef unsigned int u32; // (an unsigned long on some machines, and then %x complains)
typedef __UINT64_TYPE__ u64;

typedef __INT8_TYPE__ s8;
typedef __INT16_TYPE__ s16;
typedef signed int s32;
typedef __INT64_TYPE__ s64;

#ifndef __cplusplus
typedef _Bool bool;
#define true ((bool) 1)
#define false ((bool) 0)
#endif

typedef unsigned long pointer; // an address: this is as big as one on every machine
#ifndef ARCH_linux
#define NULL ((void *) 0)
typedef __SIZE_TYPE__ size_t;
typedef s64 time_t;
#endif

#define MAX_UNSIGNED 0xffffffff
#define MAX_U32 MAX_UNSIGNED
typedef u64 ptrsize_t;

// This is how a capability ID (in any cap_table) is made up
typedef union {
	u32 id;
	struct {
		unsigned index:20;   // index into the array
		unsigned version:12; // version number, incremented whenever
		                     // the capability is destroyed
	} split;
} cap_id;
