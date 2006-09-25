SECTIONS {
	. = kernel_base; /* (from the Makefile) */
	
	/* ensure the headers are at the start: initldr's first */
	.init_header : {
		*(.init_header);
		*(.mb_header);
	}

	.init : {
		*(init)
	}
	
	.initdata : {
		*(initdata)
	}

	einit = .;

	.text : {
		*(.text)
		*(.text.*)
	}
	
	.rodata : {
		*(.rodata)
		*(.rodata.*)
		*(.gnu.linkonce.r.*)
	}

	/* Each CPU's own variables. These are at negative offsets from the start
	   of its gs segment, which is end_cpu_bss (see start.s). It takes no
	   space here: .bss has it */
	.tbss : {
		*(.tbss)
		*(.tbss.*)
	}

	.data :	{
		*(.data)
		*(.data.*)
	}
	
	edata = . ;

	.bss ALIGN(64) : {
		. = ALIGN(64) + SIZEOF(.tbss);
		. = ALIGN(64);
		end_cpu_bss = . ;
		/* (start.s writes its own address there) */
		. = . + 4;
		*(.bss)
		*(.bss.*)
		*(COMMON)
	}
	
	end = . ;
}
