//              ---- x86-multiboot.h ----
// this source code (making up part the MM kernel)
// is copyright 2006 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

typedef struct elf_section_header_table_s {
	u32 num;
	u32 size;
	u32 addr;
	u32 shndx;
} elf_section_header_table_t;

struct module_s;

struct multiboot_s {
	u32 flags;
	u32 mem_lower;
	u32 mem_upper;
	u32 boot_device;
	char * cmdline;
	u32 module_count;
	struct module_s * modules;
	elf_section_header_table_t elf_sec;
	// And some other stuff we don't care about yet
};

struct module_s {
	pointer module_start;
	pointer module_end;
	char * name;
	u32 loaded;
};

extern struct multiboot_s * mb_info;
