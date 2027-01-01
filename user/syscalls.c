//              ---- syscalls.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

// (each function checks the caps it gets)

// Is there an array of caps there ? (or none)
static bool check_caps(pointer address, pointer count){
	return count == 0 || (count <= IPC_SIZE / sizeof(cap_id) && check_addr(address, count * sizeof(cap_id)));
}

static bool allowed(enum process_rights right){
	return (running_proc()->rights & right) != 0;
}

pointer syscall_do(pointer id, pointer a, pointer b, pointer c, pointer d, pointer e){
	cap_id cap = { a };
	switch(id){
		case 0: // balloc ( size , later )
			return vus_alloc(a, b);
		case 1: // bunalloc ( address , size )
			return check_addr(a, b) && vus_free(a, b);
		case 2: // palloc ( address , size , combining )
			return allowed(right_hardware) ? phys_grab_range(a, b, c == 1) : 0;
		case 3: // virt_copy ( src , dest , size )
			return check_addr(a, c) && check_addr(b, c) && virt_copy(b, a, c);
		case 4: // get_module_name ( index , name , name_length , module_size )
			return allowed(right_modules) && check_addr(b, c) && check_addr(d, sizeof(size_t)) && module_details(a, b, c, d);
		case 5: // map_module ( index , address , size )
			return allowed(right_modules) && check_addr(b, c) && module_map(a, b, c);
		case 6: // create_cap ( cap , caps , type )
			return check_addr(b, sizeof(cap_id[2])) && c == ipc_cap_t && cap_create_us(cap, b, ipc_cap_t, 0);
		case 7: // give_cap ( cap , donation )
			return cap_move((cap_id){ b }, cap).id;
		case 8: // cap_destroy ( cap )
			return cap_destroy(cap);
		case 9: // ipc_reply ( cap , message , size , transfer , transfer_max )
			return check_addr(b, c) && check_caps(d, e) && ipc_reply(cap, b, c, (cap_id *)d, e);
		case 10: // ipc_recv ( cap , message , size * 2 + block , transfer , transfer_max )
			if(!check_addr(a, sizeof(cap_id)) || !check_addr(b, c >> 1) || !check_caps(d, e)) return 0;
			return ipc_recv((cap_id *)a, b, c >> 1, (cap_id *)d, e, c & 1);
		case 11: // ipc_send ( cap , message , size , transfer , transfer_max )
			if(!check_addr(b, c) || !check_caps(d, e)) return 0;
			return ipc_send(&cap, b, c, (cap_id *)d, e);
		case 12: // ipmm_create ( cap , caps , size )
			return check_addr(b, sizeof(cap_id[2])) && cap_create_us(cap, b, ipmm_cap_t, c);
		case 13: // ipmm_details ( cap , addr , size , endian )
			return check_addr(b, sizeof(pointer)) && check_addr(c, sizeof(size_t)) &&
				check_addr(d, sizeof(bool)) && ipmm_details(cap, b, c, d);
		case 14: // ipmm_update ( cap )
			return ipmm_update(cap);
		case 15: // thread_selfid ( )
			return running_thread()->id.id;
		case 16: // thread_create ( start , stack )
			// (either can be the end of something)
			return (check_addr(a, 1) && check_addr(b - 1, 1)) ? thread_create(a, b).id : 0;
		case 17: // thread_pause ( cap )
			return thread_pause(cap);
		case 18: // thread_resume ( cap )
			return thread_resume(cap);
		case 19: // thread_sleep ( msec )
			return thread_sleep(a);
		case 20: // thread_destroy_self ( )
			thread_delete_self();
			return false;
		case 21: // thread_destroy ( cap )
			return thread_delete(cap);
		case 22: // yield ( )
			yield();
			return true;
		case 23: // create_process ( force_local , machine_type , size )
			return check_addr(b, c) ? us_process_create(a, b, c).id : 0;
		case 24: // process_map ( cap , start , local , size , read_only )
			return check_addr(b, d) && check_addr(c, d) && process_map(cap, b, c, d, e == 1);
		case 25: // process_thread_create ( cap , start , stack )
			// (it can get its own stack)
			return check_addr(b, 1) && (c == 0 || check_addr(c - 1, 1)) && process_thread_create(cap, b, c);
		// (26 and 27 are grab_ioports and release_ioports ( start , size ))
		case 28: // wait_irq ( irq )
			return allowed(right_hardware) && wait_irq(a);
		case 29: // get_time ( time )
			if(!check_addr(a, sizeof(time_t))) return false;
			*(time_t *)a = get_time();
			return true;
		case 30: { // set_description ( 16 chars of it )
			union {
				u32 regs[4]; // (it's 4 bytes in each, however big they are)
				char str[17];
			} description = { .regs = { (u32)a, (u32)b, (u32)c, (u32)d } };
			description.str[16] = '\0';
			set_description(running_proc(), description.str);
			return true;
		}
		case 31: // set_thread_data ( data )
			running_thread()->data = a;
			return true;
		case 32: // get_thread_data ( )
			return running_thread()->data;
		case 33: // debug_char ( c )
			process_print(running_proc(), (char)a);
			return true;
		case 34: // net_connect ( )
			return 0; // (only NPM can use other machines: 35 to 37 are for that too)
		case 38: // process_destroy ( cap )
			return us_process_kill(cap);
		case 39: // process_exit ( )
			process_kill(running_proc());
			return false; // (it doesn't go back)
		case 40: // process_move ( cap , machine )
			return 0; // (so is this)
		case 41: // memory_unused ( )
			return mm_phys_available();
		case 42: // irq_message ( irq , message )
			return allowed(right_hardware) && check_addr(b, sizeof(struct irq_msg)) && irq_message(a, (struct irq_msg *)b);
		case 43: // process_allow ( cap , rights )
			return process_allow(cap, b);
		case 44: // random_bytes ( to , size )
			return b <= RANDOM_MAX && check_addr(a, b) && random_bytes((u8 *)a, b);
		default:
			debug_printf("DIDNT understand system call %lu\n", id);
			return false;
	}
}
