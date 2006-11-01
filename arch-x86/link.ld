SECTIONS {
	. = 0xFE000000; /* (initldr maps it here) */
	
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
