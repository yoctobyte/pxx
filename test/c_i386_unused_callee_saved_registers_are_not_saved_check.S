/* gcc -m32 side of c_i386_unused_callee_saved_registers_are_not_saved.c.
   int cs_call(int (*f)(int), int arg, int *ret): load known values into ebx,
   esi and edi, call f(arg) (cdecl), store its result in *ret, and return a
   mask of the callee-saved registers that came back changed: 1 ebx, 2 esi,
   4 edi. 0 is what the psABI asks for. */
	.text
	.globl	cs_call
	.type	cs_call, @function
cs_call:
	pushl	%ebp
	movl	%esp, %ebp
	pushl	%ebx
	pushl	%esi
	pushl	%edi
	movl	$0x11111111, %ebx
	movl	$0x22222222, %esi
	movl	$0x33333333, %edi
	pushl	12(%ebp)
	call	*8(%ebp)
	addl	$4, %esp
	movl	16(%ebp), %ecx
	movl	%eax, (%ecx)
	xorl	%eax, %eax
	cmpl	$0x11111111, %ebx
	je	1f
	orl	$1, %eax
1:	cmpl	$0x22222222, %esi
	je	2f
	orl	$2, %eax
2:	cmpl	$0x33333333, %edi
	je	3f
	orl	$4, %eax
3:	popl	%edi
	popl	%esi
	popl	%ebx
	popl	%ebp
	ret
	.size	cs_call, .-cs_call
	.section	.note.GNU-stack,"",@progbits
