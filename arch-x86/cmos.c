//              ---- cmos.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"
#include "x86-all.h"

// The clock that keeps going when the computer's off

#define CMOS_SECOND 0
#define CMOS_MINUTE 2
#define CMOS_HOUR 4
#define CMOS_DAY 7
#define CMOS_MONTH 8
#define CMOS_YEAR 9
#define CMOS_A 10
#define CMOS_B 11

static u8 __attribute__((section("init"))) cmos_read(u8 id){
	outportb(0x70, id);
	return inportb(0x71);
}

// Usually they're in BCD
static u32 __attribute__((section("init"))) date_read(u8 id){
	u8 value = cmos_read(id);
	return (cmos_read(CMOS_B) & 4) ? value : (value / 16) * 10 + value % 16;
}

static u32 __attribute__((section("init"))) hour_read(void){
	u8 value = cmos_read(CMOS_HOUR);
	bool pm = (value & 0x80) != 0;
	u8 mode = cmos_read(CMOS_B);
	value &= 0x7F;
	u32 hour = (mode & 4) ? value : (value / 16) * 10 + value % 16;
	return (mode & 2) ? hour : hour % 12 + (pm ? 12 : 0);
}

static bool __attribute__((section("init"))) is_leap(u32 year){
	return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

void __attribute__((section("init"))) init_time(void){
	static const u16 days_to_date[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
	u32 second, minute, hour, day, month, year;
	// Read it until it's the same twice, as it can change meanwhile (and give up
	// if there isn't one)
	for(int i = 0; i < 1000; i++){
		for(int j = 0; j < 10000 && (cmos_read(CMOS_A) & 0x80); j++) ; // (it's changing)
		second = date_read(CMOS_SECOND);
		minute = date_read(CMOS_MINUTE);
		hour = hour_read();
		day = date_read(CMOS_DAY);
		month = date_read(CMOS_MONTH);
		year = 2000 + date_read(CMOS_YEAR);
		if(second == date_read(CMOS_SECOND)) break;
	}
	if(month < 1 || month > 12 || day < 1 || day > 31){
		return;
	}
	u32 before = year - 1; // (the year 0 was a leap year)
	u32 days = year * 365 + before / 4 - before / 100 + before / 400 + 1;
	days += days_to_date[month - 1] + ((month > 2 && is_leap(year)) ? 1 : 0) + day - 1;
	system.time = (time_t)(((u64)days * 24 + hour) * 60 + minute) * 60 * 100 + second * 100;
	debug_printf("It's %u-%u-%u, %u:%u:%u\n", year, month, day, hour, minute, second);
}
