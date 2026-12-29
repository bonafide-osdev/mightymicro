//              ---- memfunc.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

void * memcpy(void * to, const void * from, size_t n)
{
	void *d = to;
	size_t words = n / 4;
	__asm__ volatile("rep movsl" : "+c"(words), "+D"(d), "+S"(from) : : "memory");
	n %= 4;
	__asm__ volatile("rep movsb" : "+c"(n), "+D"(d), "+S"(from) : : "memory");
	return to;
}

// (they can overlap)
void * memmove(void * to, const void * from, size_t n)
{
	if((pointer)to - (pointer)from >= n){
		return memcpy(to, from, n);
	}
	// from the end down
	u8 *d = (u8 *)to + n - 1;
	const u8 *s = (const u8 *)from + n - 1;
	__asm__ volatile("std; rep movsb; cld" : "+c"(n), "+D"(d), "+S"(s) : : "cc", "memory");
	return to;
}

void * memset(void * s, int c, size_t count)
{
	void *d = s;
	size_t words = count / 4;
	u32 fill = (u8)c * 0x01010101u;
	__asm__ volatile("rep stosl" : "+c"(words), "+D"(d) : "a"(fill) : "memory");
	count %= 4;
	__asm__ volatile("rep stosb" : "+c"(count), "+D"(d) : "a"(fill) : "memory");
	return s;
}

size_t strlen(const char * s)
{
	size_t n = 0;
	while(s[n] != '\0') n++;
	return n;
}

int strcmp(const char * s1, const char * s2)
{
	while(*s1 != '\0' && *s1 == *s2){
		s1++;
		s2++;
	}
	return (u8)*s1 - (u8)*s2;
}
