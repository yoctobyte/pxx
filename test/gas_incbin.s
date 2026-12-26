# .incbin, whole and with SKIP and COUNT, as Linux 6.18's rmpiggy.S takes
# realmode.bin; the file is this one (paths are from the current
# directory, the repository's root). feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15
	.section .rodata
	.globl	blob, blob_end, part
blob:
	.incbin	"test/gas_incbin.s", 0, 64
blob_end:
part:
	.incbin	"test/gas_incbin.s", 2, 9
	.byte	0
	.balign	8
	.incbin	"test/gas_incbin.s", 100
