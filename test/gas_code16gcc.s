# .code16gcc, as gcc -m16 writes it (Linux 6.18 arch/x86/boot): call, ret,
# leave, pushf/popf... without a suffix are the 32-bit ones. This file is
# gcc -m16 -Os -mregparm=3 -march=i386 -S output of a small C file.
# feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15
	.file	"b16.c"
	.code16gcc
	.text
	.globl	putchar16
	.type	putchar16, @function
putchar16:
	pushl	%ebp
	movl	%esp, %ebp
	pushl	%ebx
	subl	$20, %esp
	movl	%eax, %ebx
	xorl	%eax, %eax
	movl	%eax, -12(%ebp)
	movzbl	%bl, %eax
	orb	$14, %ah
	movl	%eax, -20(%ebp)
	movl	$7, -16(%ebp)
	leal	-20(%ebp), %edx
	xorl	%ecx, %ecx
	movl	$16, %eax
	call	intcall
	movl	%ebx, %eax
	addl	$20, %esp
	popl	%ebx
	popl	%ebp
	ret
	.size	putchar16, .-putchar16
	.globl	puts16
	.type	puts16, @function
puts16:
	pushl	%ebp
	movl	%esp, %ebp
	pushl	%esi
	pushl	%ebx
	movl	%eax, %esi
	xorl	%ebx, %ebx
.L4:
	movsbl	(%esi,%ebx), %eax
	testb	%al, %al
	je	.L8
	call	putchar16
	incl	%ebx
	jmp	.L4
.L8:
	addl	%ebx, counter
	movl	%ebx, %eax
	popl	%ebx
	popl	%esi
	popl	%ebp
	ret
	.size	puts16, .-puts16
	.globl	mul
	.type	mul, @function
mul:
	pushl	%ebp
	movl	%esp, %ebp
	pushl	%esi
	pushl	%ebx
	movl	%eax, %esi
	movl	%edx, %ebx
	imull	%ecx, %ebx
	movl	%ecx, %eax
	mull	%esi
	addl	%ebx, %edx
	movl	counter, %ecx
	movl	%ecx, %ebx
	sarl	$31, %ebx
	addl	%ecx, %eax
	adcl	%ebx, %edx
	popl	%ebx
	popl	%esi
	popl	%ebp
	ret
	.size	mul, .-mul
	.globl	sw
	.type	sw, @function
sw:
	leal	-1(%eax), %edx
	cmpl	$4, %edx
	ja	.L13
	movsbl	CSWTCH.8-1(%eax), %eax
	ret
.L13:
	movl	$-1, %eax
	ret
	.size	sw, .-sw
	.globl	loopy
	.type	loopy, @function
loopy:
	pushl	%ebp
	movl	%esp, %ebp
	pushl	%esi
	pushl	%ebx
	movl	%eax, %esi
	movl	%edx, %ecx
	xorl	%edx, %edx
	movb	$3, %bl
.L15:
	cmpl	%ecx, %edx
	jge	.L18
	movb	%dl, %al
	mulb	%bl
	movb	%al, (%esi,%edx)
	incl	%edx
	jmp	.L15
.L18:
#APP
# 8 "b16.c" 1
	pushfl; popfl
# 0 "" 2
#NO_APP
	popl	%ebx
	popl	%esi
	popl	%ebp
	ret
	.size	loopy, .-loopy
	.section	.rodata
	.align 4
	.type	CSWTCH.8, @object
	.size	CSWTCH.8, 5
CSWTCH.8:
	.byte	10
	.byte	22
	.byte	31
	.byte	47
	.byte	5
	.local	counter
	.comm	counter,4,4
