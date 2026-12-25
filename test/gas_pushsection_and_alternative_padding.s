# .pushsection/.popsection and Linux's ALTERNATIVE padding: the original
# code is padded to the length of a replacement assembled LATER, in another
# section, by a .skip whose size is a difference of forward labels.
# feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15
	.text
	.globl	f
f:
	# ALTERNATIVE "nop", "movl $1, %eax; movl $2, %ecx", X86_FEATURE_X
740:
	nop
741:
	.skip -(((744f-743f)-(741b-740b)) > 0) * ((744f-743f)-(741b-740b)),0x90
742:
	.pushsection .altinstructions,"a"
	.long 740b - .
	.long 743f - .
	.word 77
	.byte 742b-740b
	.byte 744f-743f
	.popsection
	.pushsection .altinstr_replacement, "ax"
743:
	movl	$1, %eax
	movl	$2, %ecx
744:
	.popsection
	# nested: an exception table entry pushed from inside another push
	.pushsection .discard.addressable,"aw"
	.quad	f
	.pushsection __ex_table,"a"
	.long	750f - .
	.long	751f - .
	.popsection
	.quad	f + 8
	.popsection
750:
	movl	(%rdi), %eax
751:
	# a replacement shorter than the original: no padding
760:
	movl	$3, %eax
	movl	$4, %ecx
761:
	.skip -(((764f-763f)-(761b-760b)) > 0) * ((764f-763f)-(761b-760b)),0x90
762:
	.pushsection .altinstr_replacement, "ax"
763:
	nop
764:
	.popsection
	ret
	# .type as Linux's linkage.h writes it, and .size through an equate
	.type	g1 STT_FUNC
g1:	ret
	.set	.L__sym_size_g1, . - g1
	.size	g1, .L__sym_size_g1
	.type	g2, @function
g2:	nop
	ret
	.size	g2, . - g2
	.type	g3 STT_NOTYPE
g3:	ret
	.type	o1, %object
	.data
o1:	.quad	1
	.size	o1, 8
