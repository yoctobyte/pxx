# Indirect far jumps and calls with the pointer's size spelled: lcallw
# *mem (m16:16; Linux 6.18 arch/x86/boot/pm.c) and ljmpl *mem (m16:32),
# in 16- and 32-bit code, against as --32.
# feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15
	.text
	.code16gcc
	lcallw	*boot_params+520
	lcall	*fp
	ljmpw	*fp
	lcalll	*fp
	ljmpl	*(%bx)
	.code16
	lcallw	*fp
	lcalll	*fp
	ljmp	*4(%si)
	.code32
	lcallw	*fp
	ljmpw	*(%eax)
	lcall	*fp
	ljmpl	*8(%ebx,%ecx,4)
	.data
fp:	.long 0, 0
boot_params:	.space 600
