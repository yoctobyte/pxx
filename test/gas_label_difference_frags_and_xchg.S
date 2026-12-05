/* A label difference in an instruction operand is a constant (the short
   form) only when both labels are already defined in one gas frag; a
   relaxable branch, an alignment or an .org ends a frag, a call, .skip,
   .p2align 0 or a section switch does not. And xchg between registers as gas
   writes it. Checked against as --64 and as --32.
   feature-gas-a-label-difference-across-a-frag-is-not-a-constant */
	.text
	.code16
start:	nop
a1:	subw	$(a1 - start), %bx
	subw	$(fwd - start), %bx
	jmp	1f
1:	subw	$(a1 - start), %bx
b1:	subw	$(b1 - 1b), %bx
	subw	$(1b - start), %bx
	.p2align 0
x:	subw	$(x - 1b), %bx
	.p2align 1
c1:	subw	$(c1 - b1), %bx
	.org	.+2
d1:	subw	$(d1 - c1), %bx
	call	start
	.skip	3
e1:	subw	$(e1 - d1), %bx
	movw	$(e1 - d1), %ax
	movl	%cs:(e1 - d1)(%bx), %eax
	movl	%cs:(e1 - a1)(%bx), %eax
	loop	e1
	.data
	.long	0
	.text
f1:	subw	$(f1 - e1), %bx
	xchgl	%ebp, %esi
	xchg	%ax, %si
	xchg	%ax, %ax
	.code32
fwd:	xchg	%ecx, %edx
	xchg	%eax, %edi
	xchg	%esi, %eax
	xchgb	%al, %cl
	xchg	%ecx, (%esi)
	subl	$(fwd - f1), %ebx
