/* gas's short immediate forms (83 ib, the accumulator 04+8r/05+8r, D0/D1
   for a shift by one) and a symbol in a 16- or 8-bit immediate (GRUB's
   real-mode `movw $msg, %si`). .text must be byte-identical to gcc -c.
   bug-gas-uses-the-long-immediate-forms, bug-gas-a-symbol-in-a-16-bit-immediate */
	.text
	cmpl $1000, %eax
	addw $1000, %ax
	andb $0x7f, %al
	cmpl $5, %eax
	addq $1000, %rax
	addq $1000, %r8
	andb $1, %r8b
	subl $5, 8(%rsp)
	shll $1, %ecx
	shrq $1, 8(%rsp)
	cmpl $b, %eax
	xorl $0x12345, x(%rip)
	.code32
	cmpl $1000, %eax
	andl $-16, %esp
	orw $0x300, %ax
	.code16
	cmpw $1000, %ax
	orl $0x10000, %eax
	cmpw $b, %ax
	andw $0x7f00, %bx
	.code16
a:
	movw $b, %si
	movw $(b - a), %si
	movw $(0x7C00 + b - a), %si
	cmpw $b, %ax
	movb $b, %al
	movw $(b - a), %bx
	.code32
	movw $b, %si
	movw $(b - a), %dx
	.code64
	movw $b, %cx
	.code64
b: .long 0
x: .long 0
