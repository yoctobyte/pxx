# Which relocation a 32-bit field of 64-bit code gets, as gas chooses it:
# a displacement, a REX.W immediate and push are sign-extended
# (R_X86_64_32S), any other immediate is R_X86_64_32.
# feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15
	.text
	movl $sym, %eax
	addl $sym, %esp
	movq $sym, %rax
	pushq $sym
	movl sym, %eax
	movl sym(%rbx), %ecx
	cmpl $sym, %edx
	andq $sym, %rdi
	movl $sym, (%rdi)
	movq $sym, 8(%rdi)
	fs movl $sym, %eax
	movl $sym, %r9d
