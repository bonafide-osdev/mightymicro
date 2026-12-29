//              ---- screen.c ----
// this source code (making up part of the MM kernel)
// is copyright 2007 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

// The debug output can go to the screen too, for machines without another way to
// see it. (The console can't have the screen then)
#ifdef OUT_SCREEN

#define SCREEN 0xB8000
#define COLUMNS 80
#define ROWS 25
#define BLANK 0x0700 // (light grey, on black)

static volatile u16 *screen = NULL;
static size_t screen_pos = 0;
static lock_t screen_lock = { MAX_ATOMIC_T, 0 };

static void screen_clear(size_t from){
	for(size_t i = from; i < COLUMNS * ROWS; i++){
		screen[i] = BLANK;
	}
}

bool __attribute__((section("init"))) screen_init(void){
	pointer mapped = mm_valloc(PAGE_SIZE);
	if(mapped == 0 || !paging_map(mapped, SCREEN, WRITABLE | PRESENT)){
		return false;
	}
	screen = (volatile u16 *)mapped;
	screen_clear(0);
	return true;
}

void screen_output(char c){
	if(screen == NULL){
		return; // (it isn't there yet)
	}
	lock_grab(&screen_lock);
	if(c == '\n'){
		screen_pos += COLUMNS - screen_pos % COLUMNS;
	}else{
		screen[screen_pos++] = BLANK | (u8)c;
	}
	if(screen_pos >= COLUMNS * ROWS){
		for(size_t i = 0; i < COLUMNS * (ROWS - 1); i++){
			screen[i] = screen[i + COLUMNS];
		}
		screen_clear(COLUMNS * (ROWS - 1));
		screen_pos -= COLUMNS;
	}
	lock_release(&screen_lock);
}

#else
typedef int no_screen; // (there has to be something here)
#endif
