# `. = label + N` moves the location counter as .org does (no symbol `.`),
# also past forward jumps that relax; and pushw/popw of memory carry 0x66
# (they were the 64-bit forms); a special section name with a suffix
# takes its attributes (.data..x,"a" is writable). Linux's relocate_kernel_64.S.
# feature-nodisx-linux-recipe
	.text
	.globl	vectors
vectors:
	.macro vec n
	. = vectors + (\n * 8)
	pushq	$\n
	jmp	handler
	.endm
	vec 0
	vec 1
	vec 2
	nop
	vec 4
	.fill 300, 1, 0x90
handler:
	pushw	(%rax)
	popw	2(%rsp)
	pushw	8(%r12)
	pushq	(%rbx)
	ret
	.section .data..relocate_kernel,"a"
saved:	.quad 0
	.section .text.extra,"a"
	ret
# a right shift is logical, as gas has it: GENMASK_ULL (~0 >> N);
# a branch to a local symbol of another section is PC32, not PLT32;
# `.skip 0` counts as data before an alignment's nops
	.data
	.quad	-16 >> 2
	.quad	((1 << 63) | ((~0 << 40) & (~0 >> 16)) | 0xffff0000)
	.section .text.other,"ax"
local_other:
	ret
	.text
	call	local_other
	jmp	local_other
	call	vectors
	.skip	0, 0x90
	.balign	16
	ret
