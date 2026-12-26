# The AVX/AVX2 integer instructions Linux 6.18's sha256-avx-asm.S and
# sha256-avx2-asm.S use, and blake2s-core.S's AVX-512 ones (vprord,
# vpermi2d), each shape with low and high registers and memory, against
# gas's bytes. feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15
	.text
	.globl	avxint
avxint:
	vpaddd	%xmm1, %xmm0, %xmm0
	vpaddd	%xmm9, %xmm8, %xmm10
	vpaddd	16(%rsi), %xmm3, %xmm4
	vpaddd	(%rsi,%rcx), %ymm11, %ymm12
	vpaddq	%xmm5, %xmm4, %xmm4
	vpxor	%xmm15, %xmm4, %xmm3
	vpxor	%ymm2, %ymm3, %ymm4
	vpor	%xmm2, %xmm3, %xmm3
	vpand	%ymm9, %ymm1, %ymm2
	vpshufb	%xmm10, %xmm4, %xmm4
	vpshufb	%ymm13, %ymm5, %ymm5
	vpshufb	mask(%rip), %ymm1, %ymm1
	vpsrld	$10, %xmm2, %xmm4
	vpsrld	$7, %ymm9, %ymm12
	vpslld	$(32-18), %xmm1, %xmm1
	vpsrlq	$17, %ymm2, %ymm3
	vpsrldq	$4, %xmm1, %xmm2
	vpshufd	$0b01010000, %xmm0, %xmm2
	vpshufd	$0x93, %ymm11, %ymm2
	vpalignr $4, %xmm0, %xmm1, %xmm2
	vpalignr $12, %ymm8, %ymm9, %ymm10
	vperm2i128 $0x20, %ymm2, %ymm0, %ymm4
	vperm2i128 $0x31, %ymm13, %ymm1, %ymm3
	vextracti128 $1, %ymm8, %xmm8
	vextracti128 $1, %ymm2, 16(%rdi)
	vinserti128 $1, %xmm3, %ymm2, %ymm2
	vpblendd $0xf0, %ymm1, %ymm2, %ymm3
	vpmovzxbd 8(%rax), %ymm9
	vpmovzxbd (%rax), %ymm8
	vmovq	%rcx, %xmm5
	vmovq	%xmm5, %rcx
	vmovq	%xmm1, %xmm9
	vmovq	8(%rsp), %xmm2
	vmovq	%xmm2, 8(%rsp)
	vmovd	%eax, %xmm1
	vmovd	%xmm1, %r9d
	vmovd	4(%rdi), %xmm3
	vmovd	%xmm3, (%rdi)
	vprord	$16, %xmm3, %xmm3
	vprord	$7, %xmm1, %xmm9
	vprord	$12, %ymm10, %ymm2
	vpermi2d %ymm7, %ymm6, %ymm8
	vpermi2d %xmm1, %xmm12, %xmm3
	vzeroupper
	ret
	.section .rodata
	.align	32
mask:	.quad	0x0405060700010203, 0x0c0d0e0f08090a0b, 0x0405060700010203, 0x0c0d0e0f08090a0b
	.text
	# BMI2's rorx (sha256-avx2-asm.S's rounds)
	rorx	$25, %r8d, %r13d
	rorx	$11, %eax, %r14d
	rorx	$6, %rbx, %r9
	rorx	$13, 8(%rsp), %ecx
	ret
