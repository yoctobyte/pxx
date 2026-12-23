# object b of link_gnu_linkonce: its own copies differ, and must lose
	.text
	.globl	other
	.type	other, @function
other:
	jmp	_Z3getv
	.section	.gnu.linkonce.t._Z3getv,"ax",@progbits
	.weak	_Z3getv
	.type	_Z3getv, @function
_Z3getv:
	movl	$100, %eax
	ret
	.section	.gnu.linkonce.d._ZTV1K,"aw",@progbits
	.weak	_ZTV1K
_ZTV1K:
	.long	1000
	.section	.gnu.linkonce.r._ZN1S1rE,"a",@progbits
	.weak	_ZN1S1rE
_ZN1S1rE:
	.long	1000
	.section	.gnu.linkonce.b._ZGVZ1fvE1x,"aw",@nobits
	.weak	_ZGVZ1fvE1x
_ZGVZ1fvE1x:
	.zero	8
