# gcc 4.7.4 without COMDAT groups writes vague linkage (inline functions,
# template instances, vtables) in .gnu.linkonce.<t|r|d|b>.<sym>, weak, in
# every object; pxx --link keeps the first copy's symbol. Object a: main.
# Exit 0 only if both calls reach a's _Z3getv (7) and the r/d/b copies
# read as a wrote them. (feature-nodisx-gcc-4-7-4-built-by-pxx)
	.text
	.globl	main
	.type	main, @function
main:
	pushq	%rbx
	call	_Z3getv
	movl	%eax, %ebx
	call	other
	addl	%eax, %ebx
	addl	_ZTV1K(%rip), %ebx
	addl	_ZN1S1rE(%rip), %ebx
	addl	_ZGVZ1fvE1x(%rip), %ebx
	leal	-24(%rbx), %eax
	popq	%rbx
	ret
	.section	.gnu.linkonce.t._Z3getv,"ax",@progbits
	.weak	_Z3getv
	.type	_Z3getv, @function
_Z3getv:
	movl	$7, %eax
	ret
	.section	.gnu.linkonce.d._ZTV1K,"aw",@progbits
	.weak	_ZTV1K
_ZTV1K:
	.long	4
	.section	.gnu.linkonce.r._ZN1S1rE,"a",@progbits
	.weak	_ZN1S1rE
_ZN1S1rE:
	.long	6
	.section	.gnu.linkonce.b._ZGVZ1fvE1x,"aw",@nobits
	.weak	_ZGVZ1fvE1x
_ZGVZ1fvE1x:
	.zero	8
