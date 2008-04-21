SECTIONS {
	. = 0xFFFFFFFF80000000; /* (initldr maps it here) */
	
	/* ensure initldr's header is at the start */
	.init_header : {
		*(.init_header);
	}

	.init : {
		*(init)
	}
	
	.initdata : {
		*(initdata)
	}

	/* (up to here is freed once it's started: see arch_cleanup) */
	. = ALIGN(0x1000);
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

	/* the table of functions (see the Makefile): (address, name) pairs, then
	   zeroes */
	.ksyms : {
		ksyms = . ;
		*(.ksyms)
		QUAD(0);
		QUAD(0);
		*(.ksyms.strings)
	}

	/* (initldr maps everything before this read-only) */
	. = ALIGN(0x1000);
	sdata = .;

	.data :	{
		*(.data)
		*(.data.*)
	}
	
	edata = . ;

	.bss ALIGN(64) : {
		*(.bss)
		*(.bss.*)
		*(COMMON)
	}
	
	end = . ;
}
