# Macro arguments separated by blanks when they are registers: `%` before a
# letter is a register, not the modulo operator that joins `7 % 3`. Linux's
# calling.h: SWITCH_TO_USER_CR3 \scratch_reg \scratch_reg2.
# feature-nodisx-linux-recipe
	.macro M a:req b:req
	mov %cr3, \a
	mov \a, \b
	.endm
	.text
	M a=%r8 b=%r9
	M b=%rax a=%rbx
	M %rcx %rdx
	M %rcx, %rdx
