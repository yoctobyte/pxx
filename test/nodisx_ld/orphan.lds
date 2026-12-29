/* Orphan placement: .data.<name> sections no statement takes go after
   .data, not after the last writable section (here the init region, which
   a kernel frees once it has booted). Code orphans after .text. */
SECTIONS
{
	. = 0x400000;
	.text : { *(.text) }
	.rodata : { *(.rodata) }
	.data : { *(.data) }
	. = ALIGN(4096);
	.init.begin : { init_begin = .; }
	.init.data : { *(.init.data) }
	.init.end : { init_end = .; }
	.bss : { *(.bss) *(COMMON) }
	/DISCARD/ : { *(.note.*) *(.comment) *(.eh_frame) }
}
