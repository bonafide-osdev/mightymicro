//              ---- bfos-arch.h ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#define PAGE_SIZE 4096

typedef struct arch_system_s {

} arch_system_t;

typedef struct arch_thread_s {

} arch_thread_t;


__C bool arch_system_init(void);

__C bool arch_task_init(void);

static inline time_t get_time(void){ return 0; }
