# cmpxchg8b and cmpxchg16b, memory operands only, with and without lock and
# with an extended base register (REX.B beside REX.W): Linux's
# this_cpu_cmpxchg128 and cmpxchg_double users. feature-nodisx-linux-recipe
	.text
	.globl	f
f:
	cmpxchg16b	(%rdi)
	lock cmpxchg16b	8(%rsi)
	cmpxchg16b	%gs:(%rsi)
	cmpxchg16b	16(%r12,%rax,2)
	cmpxchg8b	(%rdi)
	lock cmpxchg8b	-4(%r9)
	cmpxchg16b	var(%rip)
	ret
	.data
var:	.quad	0, 0
