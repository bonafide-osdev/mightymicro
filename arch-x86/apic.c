//              ---- apic.c ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

static volatile u32 *local_apic = NULL; // base address of the local apic chip (in physical mem)
static mp_flt_struct_t *mp_config; // stores info about multi-processor stuff
u8 irq_redirect[16]; // which pin of the ioapic each irq is on

static inline void apic_write(u32 offset,u32 value){
	local_apic[offset/4] = value;
}

static inline u32 apic_read(u32 offset){
	return local_apic[offset/4];
}

u32 apic_cpu_id(void){
	if(local_apic != NULL)
		return ((apic_read(0x20)) >> 24);
	else
		return 0;
}

static mp_flt_struct_t __attribute__((section("init"))) *apic_probe(pointer base, pointer limit){ // check for the magical signature
	pointer *ptr;

	for (ptr = (pointer *) base; (pointer) ptr < limit; ptr++) {
		if (*ptr == MP_FLT_SIGNATURE) {
			return (mp_flt_struct_t *)ptr;
		}
	}
	return NULL;
}

bool __attribute__((section("init"))) apic_find(void){ // find the apic's mem address and set local_apic
	// really should be using cpuid to find this but what the hell
	if((mp_config=(mp_flt_struct_t *)apic_probe(0xf0000,0x100000)) != NULL ||
	   (mp_config=(mp_flt_struct_t *)apic_probe(0x9f000,0xa0000)) != NULL) {
		local_apic = (void *)mp_config->mpc->apic;
		debug_printf("APIC is at 0x%x\n (found with 0x%x->0x%x->apic)\n",(pointer)local_apic,(pointer)mp_config,(pointer)mp_config->mpc);
		return true;
	}
	return false;
}

static void __attribute__((section("init"))) apic_config(void){ // setup the apic just how we like it
	apic_write(APIC_SIVR, 0x1ff); // enable the apic and connect to idt entry 0xff

	apic_write(APIC_LINT0, 0xf1); // connect LINT0 to idt entry 0xf1
	
	apic_write(APIC_LINT1, 0xf2); // connect LINT1 to idt entry 0xf2
	
	apic_write(APIC_LVT_ER, 0xf3); // connect error to idt entry 0xf3
}

void apic_eoi(void){
	apic_write(APIC_EOI, 0);
}

static void __attribute__((section("init"))) apic_setup_devs(void){
	size_t i;
	mp_config_table_t *mpc = (mp_config_table_t *)mp_config->mpc;
	u8 *ptr;
	mp_ext_pe_t *mp_pe;
	mp_ext_ioapic_t *mp_ioapic;
	mp_ext_bus_t *mp_bus;
	mp_ext_int_t *mp_extint;
	debug_printf("There is %i entries\n",mp_config->mpc->num_entries);
	ptr = (u8 *) ((pointer)mpc + sizeof (mp_config_table_t));
	system.arch.apic_addr = mpc->apic;
	system.cpu_c = 1;

	// Set up the redirection here as well.
	for(i = 0; i < 16; i++) irq_redirect[i] = i;
	// Find the name of the ISA bus.
	int isa_bus = -1;
	for(i = 0; i < mpc->num_entries; i++) {
		switch(*ptr) {
			case 0: ptr += 20; break;
			case 1:
				mp_bus = (mp_ext_bus_t *)ptr;
				if (mp_bus->name[0] == 'I' && mp_bus->name[1] == 'S' &&
				    mp_bus->name[2] == 'A')
						isa_bus = mp_bus->bus_id;
				ptr += 8;
				break;
			default: ptr += 8;
		}
	}

	if (isa_bus == -1)
		debug_printf("Couldn't find ISA bus.\n");
	else
		debug_printf("ISA bus is 0x%x\n", isa_bus);

	ptr = (u8 *) ((pointer)mpc + sizeof (mp_config_table_t));
	for(i=0;i<mpc->num_entries;i++){
		if(*ptr == 0){ // its a cpu entry
			mp_pe = (mp_ext_pe_t *)ptr;
			if((mp_pe->cpu_flags & 0x01)==1){ // make sure she's really there (0x02 means she's me)
				size_t id = 0;
				if(!(mp_pe->cpu_flags & 0x02)){
					id = system.cpu_c;
				}
				debug_printf("CPU%i: apic_id %x apic_ver %x cpu_info %x\n",id,mp_pe->apic_id,mp_pe->apic_version,mp_pe->cpu_flags);
				cpu_add(id, mp_pe->apic_id);
			}
			ptr += 20;
		}else if(*ptr == 1){ // its a BUS
			mp_bus = (mp_ext_bus_t *)ptr;
			debug_printf("BUS: id %i \n", mp_bus->bus_id);
			ptr += 8;
		}else if(*ptr == 2){ // its a IO_APIC
			mp_ioapic = (mp_ext_ioapic_t *)ptr;
			if((mp_ioapic->ioapic_flags & 0x01)==1){
				system.arch.ioapic_addr = (pointer)mp_ioapic->addr;
				debug_printf("IOAPIC: id %i ver: %i addr 0x%x\n", mp_ioapic->ioapic_id,mp_ioapic->ioapic_version,system.arch.ioapic_addr);
			}
			ptr += 8;
		}else if(*ptr == 3){ // its an IO_INT
			mp_extint = (mp_ext_int_t *)ptr;
			if (mp_extint->src_bus == isa_bus && mp_extint->src_irq < 16){
				irq_redirect[mp_extint->src_irq] = mp_extint->dest_intin;
				debug_printf("remapping %i to %i\n",mp_extint->src_irq,mp_extint->dest_intin);
			}
			ptr += 8;
		}else if(*ptr == 4){ // its a LOCAL_INT
			debug_printf("LOCAL_INT (%i)\n",*(ptr + 4));
			ptr += 8;
		}else{ // something else
			debug_printf("Unknown!!!!! (%i)\n",*ptr);
			ptr += 8;
		}
	}
	ioapic_enable(); // (now that it's known where the irqs go)
}

static void __attribute__((section("init"))) apic_set_timer(void){
	idt_enable_kernel_mode(APIC_TIMER_INT);
	apic_write(APIC_DCR, 0xB); // count at the speed of the bus
	apic_write(APIC_LVT_T, 0x20000 | APIC_TIMER_INT); // again and again
	apic_write(APIC_ICR, 0xFFFFFF); // guess that 2^24-1 = the right timer spacing
}

bool __attribute__((section("init"))) apic_init(void){
	// local_apic is now set so we can user apic_read/write
	apic_config(); // setup the apic
	apic_setup_devs(); // setup all the connected devices
	if(system.cpu == NULL){ // (the table can leave out the only one)
		cpu_add(0, 0);
	}
	apic_set_timer(); // setup the timer (meant to be 100Hz)
	return true;
}


bool send_ipi(u8 id, u8 mode, u8 vector){
	size_t i;
	if(apic_read(APIC_ICR1) & 0x1000){
		debug_printf("ERROR: previous send not complete\n");
	}
	apic_write(APIC_ICR2, (id << 24)); // set the destination
	apic_write(APIC_ICR1, 0x4000 | ((mode & 0xf) << 8) | (vector & 0xff)); // set the data
	i = 0;
	while((apic_read(APIC_ICR1) & 0x1000) && (i < 1000)){ i++; }; // wait for it to finish, give up eventualy tho
	return ((apic_read(APIC_ICR1) & 0x1000) ? false : true); // did it fail (still delivering) or succeed ?
}

bool __attribute__((section("init"))) wakeup_AP_via_INIT(u8 phys_apicid,pointer start_eip){
	bool send_status;

	debug_printf("Asserting INIT\n");

	send_ipi(phys_apicid,0x5,0x0); // send out INIT to phys_apicid
	// sleep 10ms here (well we should, but oh well)

	send_ipi(phys_apicid,0x6,start_eip >> 12); // send out the startup
	// sleep 200ms here (well we should, but hay its ok bochs dont mind)
	send_status = send_ipi(phys_apicid,0x6,start_eip >> 12); // do it again
	// sleep 200ms here (again, i cant be bothered)
	// should retry if this fails
	debug_printf("After Startup\n");
	return send_status;
}

bool __attribute__((section("init"))) init_ap_apic(void){
	apic_config(); // setup the apic
	return true;
}

// Map one of the chips (they're after all the memory)
static pointer __attribute__((section("init"))) map_chip(pointer addr){
	pointer mapped = mm_valloc(PAGE_SIZE);
	if(mapped != 0){
		paging_map(mapped, addr, WRITABLE | PRESENT);
	}
	return mapped;
}

// Once paging is on, the apic and ioapic have to be mapped somewhere
bool __attribute__((section("init"))) init_mm_apic(void){
	local_apic = (volatile u32 *)map_chip((pointer)local_apic);
	if(system.arch.ioapic_addr != 0){
		system.arch.ioapic_addr = map_chip(system.arch.ioapic_addr);
		if(system.arch.ioapic_addr == 0) return false;
	}
	return local_apic != NULL;
}
