/* Code alignment padded with gas's nops in .code64 and .code32 (and .code16
   below), the 0x90 gas puts first after a data directive, `.p2align N,,MAX`
   skipping a pad over MAX, and `.org NEW, FILL`. Assembled in both modes and
   checked byte for byte against as. feature-gas-nop-padding-as-gas */
	.text
	.globl	g
f:	int3
	.p2align 4
	.rept 5
	int3
	.endr
	.p2align 5
	.byte	0xcc
	.p2align 4
	int3
	.p2align 6
	int3
	.p2align 4,,7
	.rept 9
	int3
	.endr
	.p2align 4,,7
	int3
	.p2align 5
	.ascii	"abc"
	.p2align 3
	call	g
	jmp	g
	.org	.+5, 0x90
g:	ret
	.p2align 8
	ret
/* .code32 inside an x86-64 object pads with the 64-bit nops; .code16 with
   its own (an i386 object keeps the 32-bit ones for .code32) */
	.code32
	int3
	.p2align 4
	int3
	.p2align 5
	.code16
	int3
	.p2align 4
	int3
	.p2align 5
	.code32
	int3
