/* got.lds: a shared i386 object with its GOT, for the GOTPC/GOTOFF row
   (tools/nodisx/ld). feature-nodisx-linux-recipe */
SECTIONS
{
	. = SIZEOF_HEADERS;
	.hash : { *(.hash) }
	.dynsym : { *(.dynsym) }
	.dynstr : { *(.dynstr) }
	.text : { *(.text*) }
	.dynamic : { *(.dynamic) }
	.got : { *(.got.plt) *(.got) }
	.data : { *(.data*) }
	/DISCARD/ : { *(.note.gnu.property) }
}
