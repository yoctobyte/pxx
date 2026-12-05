/* .code16 16-bit addressing (GRUB's real-mode boot code: `(%si)`,
   `6(%bp)`, `bi_length - L_next(%bx)`, `%es:(%di)`) and .code32 indirect
   branches (startup.S `jmp *%esi`). .text must be byte-identical to gcc -c;
   relocations are checked by the row as well.
   feature-gas-code16-16-bit-addressing, bug-gas-an-indirect-branch-in-code32 */
	.text
	.code16
a:
	movw	(%si), %ax
	movw	(%di), %ax
	movw	(%bx), %cx
	movw	(%bp), %dx
	movb	(%bx,%si), %al
	movb	(%bx,%di), %al
	movw	(%bp,%si), %ax
	movw	(%bp,%di), %ax
	movw	6(%bp), %ax
	movw	-2(%bp), %ax
	movw	0x200(%bx), %ax
	movw	-300(%bp,%si), %dx
	movl	4(%si), %eax
	movw	%ax, 2(%di)
	movb	$1, (%si)
	movw	$0x1234, 8(%bx)
	addw	(%si), %ax
	cmpb	$0, (%bx,%di)
	incw	(%bx)
	pushw	2(%bp)
	pushl	$5
	pushw	$5
	push	$1000
	pushl	$b
	pushw	$b
	lodsb
	lodsb	(%si), %al
	lodsb	%cs:(%si), %al
	pusha
	popa
	pushal
	lcall	*%cs:(b - a)
	lcall	*%ss:6(%bx)
	ljmp	*4(%si)
	movw	%es:(%di), %ax
	movw	%cs:4(%bx), %dx
	leaw	(b - a)(%si), %di
	movw	(b - a)(%bx), %ax
	movw	b(%bx), %cx
	movl	b(%bp,%di), %eax
	.code32
	jmp	*%esi
	jmp	*%eax
	call	*%ebx
	jmp	*8(%esp)
	call	*b
	movl	b, %eax
	movl	%eax, b
	movw	b, %ax
	movb	%al, b
	movl	b, %ecx
	addl	b, %edx
	movl	0x7000, %eax
	pushl	$16
	pushw	$5
	pushl	$1000
	pushw	$1000
	push	$5
	pushl	$b
	pushw	$b
	.code64
	pushq	$16
	pushq	$-3
	pushw	$5
	pushw	$1000
	push	$1000
	pushq	$b
b:	.long 0
	.data 1
v1:	.long 1
	.text
	nop
	.data 1
	.long 2
