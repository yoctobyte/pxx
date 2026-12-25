# x86 instructions Linux 6.18's headers emit through gcc, each against
# gcc's encoding. feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15
	.text
	.globl	f
f:
	xsaves64	(%rdi)
	xrstors64	(%rdi)
	xsaves	8(%rsi)
	xrstors	(%r12)
	rdfsbase	%rax
	rdgsbase	%r9
	wrfsbase	%rcx
	wrgsbase	%r15
	rdgsbase	%eax
	verw	%ax
	verw	(%rdi)
	verw	sel(%rip)
	verr	%cx
	lsl	%eax, %ecx
	lsl	%eax, %r8d
	lsl	%rax, %rdx
	lar	%ecx, %eax
	movq	%db7, %rax
	movq	%rcx, %db0
	movq	%dr6, %rdx
	outsb
	outsw
	outsl
	rep outsl
	insb
	insw
	insl
	monitor
	mwait
	monitorx
	mwaitx
	serialize
	wbnoinvd
	rdpkru
	wrpkru
	vmcall
	vmmcall
	ds
	call	*%rax
	cs
	jmp	*%rdx
	ret
	.data
sel:	.word	0
