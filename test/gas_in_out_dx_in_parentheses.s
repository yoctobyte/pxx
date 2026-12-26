# The port register of in and out in parentheses, as gas takes it: Linux's
# arch/x86/kernel/cpu/vmware.c `inl (%dx), %eax`. feature-nodisx-linux-recipe
	.text
	inl	(%dx), %eax
	inb	(%dx), %al
	inw	(%dx), %ax
	outl	%eax, (%dx)
	outb	%al, (%dx)
	inl	%dx, %eax
	outw	%ax, %dx
	ret
