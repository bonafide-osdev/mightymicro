//              ---- bfos-user.h ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

// What programs ask for: see libos for what these do. (syscalls.c has checked that
// the addresses are user ones)

__BEGINC
// Do system call id, for the running thread. Returns its result
pointer syscall_do(pointer id, pointer a, pointer b, pointer c, pointer d, pointer e);

// the boot modules
bool module_details(pointer index, pointer name, size_t name_length, pointer module_size);
bool module_map(pointer index, pointer vaddr, size_t size);

// Particular physical memory, such as a device's. Returns where it is (0: something
// else has it)
pointer phys_grab_range(pointer start, size_t size, bool combining);

// (these are 0 if it can't be made)
cap_id thread_create(pointer start, pointer stack);
cap_id us_process_create(bool force_local, pointer machine_type, size_t mt_size);
bool process_map(cap_id cap, pointer start, pointer lstart, size_t size, bool read_only);
bool us_process_kill(cap_id cap);
bool process_allow(cap_id cap, pointer rights); // (process_rights)
bool virt_copy(pointer vto, pointer vfrom, size_t size);
bool process_thread_create(cap_id cap, pointer start, pointer stack);

__ENDC
