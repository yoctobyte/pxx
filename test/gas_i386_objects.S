/* --target=i386 .S: an ELF32 EM_386 object with REL relocations, starting in
   .code32 as gas --32 does; checked byte for byte against as --32 (GRUB
   i386-pc's startup/boot/relocator files). feature-gas-i386-objects */
	.text
	.globl	f, g
f:	push	%ebp
	mov	%esp, %ebp
	mov	8(%ebp), %eax
	add	val, %eax
	movl	$val, %ecx
	leal	tab(,%eax,4), %edx
	cmpl	$val+4, %eax
	cmpl	$0, 8(%ebp)
	cmpw	$3, val
	incl	%eax
	decw	%cx
	call	ext
	call	g
	call	loc
	jmp	g
	jne	1f
	pushw	$5
	pushl	$ext
1:	pop	%ebp
	ret
	.byte	0xcc
	.p2align 4
g:	ret
loc:	ret
	.p2align 5,,3
	int3
	.p2align 6
	.code16
	movw	$tab, %ax
	movw	(%bx), %ax
	cmpw	$0, 8(%di)
	call	g
	jmp	g
	.p2align 4
	int3
	.code32
	.org	.+3, 0xab
	.data
val:	.long	7, ext, val+8, g
	.word	tab
tab:	.byte	1, 2
	.long	f - g
	.p2align 3
	.quad	0x1122334455667788
