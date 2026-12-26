# SSE4.1 pinsrb/d/q and pextrb/d/q (register and memory forms, extended
# registers) and BMI1 andn: Linux's arch/x86/crypto and lib/crypto.
# feature-nodisx-linux-recipe
	.text
	pinsrd	$1, %eax, %xmm0
	pinsrd	$2, (%rdi), %xmm9
	pinsrq	$1, %r10, %xmm3
	pinsrb	$5, %eax, %xmm1
	pextrd	$3, %xmm2, %ecx
	pextrd	$1, %xmm10, 4(%rsi)
	pextrq	$1, %xmm1, %rax
	pextrb	$3, %xmm4, %edx
	andn	%eax, %ebx, %ecx
	andn	(%rdi), %r8, %r9
	andn	%r12d, %r13d, %r14d
	ret
