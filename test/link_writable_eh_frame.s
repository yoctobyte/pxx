# gcc 4.7.4 without -fpic writes .eh_frame and .gcc_except_table writable
# ("aw"); pxx --link takes them (feature-nodisx-gcc-4-7-4-built-by-pxx)
	.text
	.globl	main
	.type	main, @function
main:
	.cfi_startproc
	movl	$0, %eax
	ret
	.cfi_endproc
	.section	.eh_frame,"aw",@progbits
	.long 0
	.section	.gcc_except_table,"aw",@progbits
	.long 1
