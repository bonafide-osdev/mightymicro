//              ---- bfos-types.h ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

typedef __UINT8_TYPE__ u8;
typedef __UINT16_TYPE__ u16;
typedef __UINT32_TYPE__ u32;
typedef __UINT64_TYPE__ u64;

typedef __INT8_TYPE__ s8;
typedef __INT16_TYPE__ s16;
typedef __INT32_TYPE__ s32;
typedef __INT64_TYPE__ s64;

#ifndef __cplusplus
typedef _Bool bool;
#define true ((bool) 1)
#define false ((bool) 0)
#endif

typedef u32 pointer;
//#define NULL ((pointer) 0)
//typedef u32 size_t;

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
