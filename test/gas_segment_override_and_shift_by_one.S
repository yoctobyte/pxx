/* Segment-override memory operands and one-operand shifts (GRUB's
   lnxboot.S `movw %cs:(reg_edx - start), %dx`, startup_raw.S `sall %eax`,
   and C TLS's `%fs:0`). Assembled by pxx --emit-obj and by gcc -c; the .text
   bytes must be identical. Only forms whose encoding gas and pxx both pick
   alike: .code32 absolute addresses are left out (pxx writes the SIB no-base
   form there on purpose, see gasfront.inc).
   bug-asm-a-segment-override-operand */
	.text
	.code64
a:
	movq	%fs:0, %rax
	movl	%fs:(%rax), %eax
	movl	%gs:8, %eax
	movq	%gs:16(%rdi), %rcx
	movl	%es:(%rdi), %eax
	movl	%ds:(%rax), %eax
	movl	%ds:(%rbp), %eax
	movl	%ss:(%rbp), %eax
	movl	%ss:(%rsp), %eax
	movl	%ss:(%rax), %eax
	movl	%ds:4(%rsp), %eax
	sall	%eax
	shrq	%rdx
	sarb	%al
	shlw	%cx
	rolq	%r9
	shrl	8(%rsp)
	.code32
	movb	%es:(%edi), %al
	movl	%gs:4(%ebx), %eax
	sall	%eax
	shrw	%ax
	sarl	%ecx
	.code16
	movw	%cs:(b - a), %dx
	movl	%cs:(b - a), %ebp
	movb	%cs:(b + 2 - a), %dh
	movw	%ds:(b - a), %ax
	movw	%es:(%edi), %ax
	sall	%eax
	shrw	%ax
	.code64
b:
	.long	0
