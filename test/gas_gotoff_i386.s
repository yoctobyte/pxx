# @GOTOFF in an i386 object: a displacement from the GOT base in %ebx, as
# Linux's 32-bit vDSO reads its data pages (vclock_gettime.c, -m32 -fPIC).
# R_386_GOTOFF against the symbol, the addend in the field; and the GOT
# base itself, `addl $_GLOBAL_OFFSET_TABLE_, %reg` after the pc thunk,
# which gas makes R_386_GOTPC with the field's offset in the instruction.
# feature-nodisx-linux-recipe
	.text
	.globl	f
f:
	call	__x86.get_pc_thunk.bx
	addl	$_GLOBAL_OFFSET_TABLE_, %ebx
	call	__x86.get_pc_thunk.ax
	addl	$_GLOBAL_OFFSET_TABLE_, %eax
	leal	_GLOBAL_OFFSET_TABLE_+4(%ebx), %ecx
	movl	pvclock_page@GOTOFF(%ebx), %eax
	movl	pvclock_page@GOTOFF+8(%ebx), %edx
	leal	vdso_data@GOTOFF(%ebx,%ecx,4), %esi
	ret
__x86.get_pc_thunk.bx:
	movl	(%esp), %ebx
	ret
__x86.get_pc_thunk.ax:
	movl	(%esp), %eax
	ret
	.data
	.globl	pvclock_page
pvclock_page:
	.long	1, 2, 3
	.globl	vdso_data
vdso_data:
	.long	4
