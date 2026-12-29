//              ---- loader.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

// Starts the first program: the boot module called loader.bin, which starts the
// others

// What it starts with (see its header.s)
struct program_header {
	u32 magic;
	pointer start; // where it goes
	pointer edata; // the end of what's in the module
	pointer bss;
	pointer end; // the end of the bss
	pointer entry;
	pointer data; // the first page that it writes to
};

#define PROGRAM_MAGIC 0x12345678

static const mod_t *find_loader(void){
	for(size_t i = 0; i < system.mod_c; i++){
		if(strcmp(system.mods[i].name, "loader.bin") == 0){
			return &system.mods[i];
		}
	}
	return NULL;
}

// Copy the program to where it goes in the running process. Returns where it
// starts, or 0 if it can't be
static pointer load_image(const struct program_header *image, size_t size){
	if(size < sizeof(struct program_header) || image->magic != PROGRAM_MAGIC){
		debug_printf("\tBad voodoo\n");
		return 0;
	}
	debug_printf("\tMagic ok\n");
	debug_printf("\tLoad address = 0x%lx\n", image->start);
	debug_printf("\tText/data end = 0x%lx\n", image->edata);
	debug_printf("\tBSS start = 0x%lx\n", image->bss);
	debug_printf("\tBSS end = 0x%lx\n", image->end);
	debug_printf("\tEntry point = 0x%lx\n", image->entry);
	debug_printf("\tData start = 0x%lx\n", image->data);
	if(image->start % PAGE_SIZE != 0 || image->edata <= image->start || image->edata - image->start > size ||
	   image->bss < image->edata || image->end < image->bss ||
	   image->data % PAGE_SIZE != 0 || image->data > image->edata ||
	   image->entry < image->start || image->entry >= image->data){
		debug_printf("\tIt doesn't make sense\n");
		return 0;
	}
	// (the bss is 0 already, as all new pages are)
	if(!vus_falloc(image->start, image->end - image->start)){
		debug_printf("\tFailed to vus_falloc mem for it\n");
		return 0;
	}
	memcpy((void *)image->start, image, image->edata - image->start);
	// The code can't be written to from now on, as it can't be run until then
	for(pointer page = image->start; page < image->data; page += PAGE_SIZE){
		pointer phys = vus_grab(running_proc(), page, false);
		bool ok = phys != 0 && vus_map(running_proc(), page, phys, MR_READ);
		if(phys != 0) mm_phys_free(phys);
		if(!ok){
			return 0;
		}
	}
	return image->entry;
}

// This runs in the new process, so its memory can just be written to
static void load(thread_t *t){
	const mod_t *mod = find_loader();
	size_t size = mod->end - mod->start;
	debug_printf("Loading module %s\n", mod->name);
	pointer image = mm_valloc(size);
	if(image == 0){
		debug_printf("FAILED: there's no memory for it\n");
		return;
	}
	for(size_t i = 0; i < size; i += PAGE_SIZE){ // (modules start on a page)
		paging_map(image + i, mod->start + i, PRESENT | WRITABLE);
	}
	pointer entry = load_image((const struct program_header *)image, size);
	mm_free(image);
	if(entry != 0){
		debug_printf("Entering user-space\n");
	}
	if(entry == 0 || program_thread_create(t->process, entry, 0).id == 0){
		debug_printf("FAILED: can't start it\n");
	}
}

bool have_loader(void){
	return find_loader() != NULL;
}

bool start_loader(void){
	process_t *p = process_create("loader");
	if(p == NULL) return false;
	p->priority = finished_soon; // (like the programs it starts)
	p->rights = right_all;
	pointer stack = mm_valloc(STACK_SIZE);
	thread_t *t = (stack == 0) ? NULL : kernel_thread_create(p, load, stack, STACK_SIZE);
	if(t != NULL) reschedule_thread(t);
	process_unuse(p); // (the thread keeps it)
	return t != NULL;
}
