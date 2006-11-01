#define debug_printf printf

#ifndef ARCH_linux
extern lock_t print_lock; // hold it to print some lines together
#endif
