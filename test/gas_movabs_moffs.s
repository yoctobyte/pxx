	.text
	.globl f
f:
	movabs 34359738368, %rax
	movabs 0x1122334455667788, %eax
	movabs 16, %al
	movabs %rax, 0x800000000
	movabs %ax, 8
	movabsq $5, %rcx
	ret
