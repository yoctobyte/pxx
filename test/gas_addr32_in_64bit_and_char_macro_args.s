# 32-bit addressing in 64-bit code (the 0x67 prefix, before REX, after a
# segment override, with 66 and lock), as Linux's crc32c-3way.S
# `lea (%ecx,%ecx,2), %eax`; and character constants as macro arguments,
# a blank among them, as relocate_kernel_64.S's print_reg.
# feature-nodisx-linux-recipe
	.macro P a, b, c, d, r
	movb	$\a, %al
	movb	$\b, %al
	movb	$\c, %al
	movb	$\d, %al
	mov	\r, %rax
	.endm
	.text
	lea	(%ecx,%ecx,2), %eax
	movl	(%esi), %eax
	lea	8(%r9d,%eax,4), %rdx
	movw	(%eax), %ax
	movl	%gs:4(%edi), %ecx
	lock incl	(%edx)
	movq	%r10, 16(%r11d)
	P	'r', '8', ' ', ':', %r8
	movb	$' ', %al
	ret
