# 16-, 32- and 64-bit code in one i386 object, as Linux 6.18's realmode
# trampoline_64.S has: the 64-bit relocations become i386 ones, as gas
# makes them. feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15
	.code16
	.text
t16:	movw $1, %ax
	.code32
t32:	movl $tr, %eax
	ljmpl $0x10, $t64
	.code64
	.balign 4
t64:	jmpq *tr(%rip)
	movq %rax, %cr3
	leaq t16(%rip), %rdx
	.data
tr:	.long t64
	.text
	.code64
	# a 32-bit immediate in 64-bit code is an R_386_32 here (R_X86_64_32 in an x86-64 object)
	addl	$tr, %esp
	movl	$tr, %eax
	movw	$0x18, %dx
