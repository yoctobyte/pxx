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
	.text
	movnti	%eax, (%rdi)
	movnti	%rax, 8(%rsi)
	movnti	%r9, (%r10)
	ds call	*%rax
	ds jmp	*%rcx
	# .purgem: a macro defined again after it is purged
	.macro once v
	.byte \v
	.endm
	once 1
	.purgem once
	.macro once v
	.byte \v + 1
	.endm
	once 1
	.octa	0x0f0e0d0c0b0a09080706050403020100
	.octa	1, -1
	.octa	0x1234
	# the indirect far jump spelled with its size (reboot.c, trampoline_64.S)
	ljmpl	*24(%rax)
	ljmpl	*sel(%rip)
	lcalll	*(%rdi)
	ljmp	*8(%r9)
	emms
