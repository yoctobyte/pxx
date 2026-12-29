# "M" and "S" sections keep SHF_MERGE, SHF_STRINGS and their entry size,
# as gas writes them: Linux's annotate table and a string section, beside
# a section with neither.
	.text
	.globl	start_here
start_here:
	nop
1:	ret
	.pushsection .discard.annotate_insn,"M",@progbits,8
	.long	1b - .
	.long	2
	.popsection
	.section .rodata.str1.1,"aMS",@progbits,1
	.asciz	"merge me"
	.section .plain_table,"a",@progbits
	.quad	7
