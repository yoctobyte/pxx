# movd with a 64-bit GP register is movq (REX.W), as gas encodes it; gcc 14
# writes `movd %rbp, %xmm0` (libstdc++'s stringbuf::_M_sync)
	.text
	.globl f
f:
	movd	%rbp, %xmm0
	movd	%r10, %xmm3
	movd	%xmm1, %rax
	movd	%xmm9, %r11
	movd	%eax, %xmm0
	movd	%xmm2, %ecx
	movd	%xmm0, (%rdi)
	movd	(%rsi), %xmm5
	ret
