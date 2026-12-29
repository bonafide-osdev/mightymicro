//              ---- main.c ----
// this source code (making up part of the MM kernel)
// is copyright 2006 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "bfos-all.h"

static int l2str(unsigned char *dest, unsigned long num, unsigned short base) {
	unsigned char j=0, i,r;
	unsigned long temp;
	unsigned char tmp;

	if(base > 16){
		base = 16;
	}
	if(num >= base){
		do {
			temp = (num%base);
			if(temp < 10){
				dest[j++] = '0' + temp; //Get the ascii code of the digit
			}else{
				dest[j++] = 'A' + (temp-10); // Get the ascii code of the letter
			}
			num = num / base;
		} while(num);
		r = j;
		dest[j--]='\0'; //Null terminate the string

		// But now dest is reversed so reverse it
		for(i=0; i<=j; --j,i++) {
			tmp = dest[i];
			dest[i] = dest[j];
			dest[j] = tmp;
		}
	}else{
		r = 1;
		if(num < 10){
			dest[j++] = '0' + num; //Get the ascii code of the digit
		}else{
			dest[j++] = 'A' + (num-10); // Get the ascii code of the letter
		}
		dest[j] = '\0';
	}
	return r;
}

int vsprintf(char *result,const char *frmt,va_list args){
	int i=0,o=0,i2=0;
	char *c;
	char c2;
	while(frmt[i] != '\0'){
		if(frmt[i] != '%'){
			result[o] = frmt[i];
			i++;o++;
		}else{
			// (a size_t's as big as a long)
			bool is_long = (frmt[i+1] == 'l' || frmt[i+1] == 'z');
			if(is_long) i++;
			if(frmt[i+1] == 'i' || frmt[i+1] == 'd'){
				long v = is_long ? va_arg(args, long) : va_arg(args, int);
				unsigned long size = v;
				if (v < 0) {
					result[o++] = '-';
					size = -size;
				}
				o += l2str((unsigned char *)&result[o], size, 10);
				i += 2;
			}else if(frmt[i+1] == 'x' || frmt[i+1] == 'p' || frmt[i+1] == 'u'){
				is_long |= (frmt[i+1] == 'p'); // (and so's a pointer)
				unsigned long v = is_long ? va_arg(args, unsigned long) : va_arg(args, unsigned int);
				o += l2str((unsigned char *)&result[o], v, (frmt[i+1] == 'u') ? 10 : 16);
				i += 2;
			}else if(frmt[i+1] == 's'){
				i2 = 0;
				c = va_arg(args,char *);
				while(c[i2] != '\0'){
					result[o] = c[i2];
					o++; i2++;
				}
				i += 2;
			}else if(frmt[i+1] == 'c'){
				c2 = va_arg(args, int);
				result[o] = c2;
				o++; i += 2;
			}else{
				result[o] = frmt[i];
				i++;o++;
			}
		}
	}
	result[o] = '\0';
	return 0;
}

int sprintf(char * buffer, const char * format, ...)
{
	va_list args;
	va_start(args, format);
	int result = vsprintf(buffer, format, args);
	
	va_end(args);
	return result;
}

static char printed[1000];
lock_t print_lock = { MAX_ATOMIC_T, 0 };

int printf(const char *format, ...){
	int i;

	va_list args;
	va_start(args, format);

	lock_grab(&print_lock);
	vsprintf(printed, format, args);
	va_end(args);
	for(i=0;printed[i]!=0; i++)
		debug_char(printed[i]);
	lock_release(&print_lock);
	return i;
}

// (What's printed can be mixed up with another processor's, as print_lock could be the one)
void lock_stuck(lock_t *l){
	static char text[100];
	sprintf(text, "\nSTUCK: processor %u, for the lock @ %p that %u has\n", (unsigned)my_cpu_id, (void *)l, (unsigned)l->holder);
	for(size_t i = 0; text[i] != 0; i++){
		debug_char(text[i]);
	}
	if(l != &print_lock){
		debug_backtrace(0);
	}
}
