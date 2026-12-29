//              ---- bfos-lib.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

// What the kernel uses from a C library: Linux has one, else it's in lib/ and
// arch-*/

#ifdef ARCH_linux

#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

// (it isn't marked, and -fno-builtin stops gcc from knowing what it is)
__C int printf(const char *format, ...) __attribute__((format(printf, 1, 2)));

#else

typedef __builtin_va_list va_list;
#define va_arg(v,l)      __builtin_va_arg(v,l)
#define va_start(v,l)    __builtin_va_start(v,l)
#define va_end(v)    __builtin_va_end(v)

// (these know %i %d %u %x, with l or z too, and %p %s %c)
int vsprintf(char *result, const char *frmt, va_list args) __attribute__((format(printf, 2, 0)));
int sprintf(char *buffer, const char *format, ...) __attribute__((format(printf, 2, 3)));
int printf(const char *format, ...) __attribute__((format(printf, 1, 2)));

void * memset(void * s, int c, size_t count);
void * memcpy(void * to, const void * from, size_t n);
void * memmove(void * to, const void * from, size_t n);
size_t strlen(const char * s);
int strcmp(const char * s1, const char * s2);

// Print the functions that called each other, from the one with this ebp (0: from
// the caller)
void debug_backtrace(pointer ebp);
// The function that an address is in, and how far into it
const char *ksyms_getsym(pointer address, size_t *offset);

#define assert(expr) do { \
	if (!(expr)) { \
		printf("Assertion failed at %s:%d: %s\n", __FILE__, __LINE__, #expr); \
		debug_backtrace(0); \
		halt(); \
	} \
} while(0)

#endif

__C void halt(void) __attribute__((noreturn));
