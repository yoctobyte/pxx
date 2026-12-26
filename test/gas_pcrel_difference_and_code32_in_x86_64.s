# What Linux 6.18's arch/x86/boot/compressed/head_64.S needs of an x86-64
# object, against gas's objdump -dr:
# - X - B, B in the section written to, as an instruction's immediate or
#   displacement: R_X86_64_PC32 against X (`subl $(_end - startup_32)`);
#   in a byte or a word, PC8/PC16 (boot/header.S `.byte start_of_setup-1f`);
# - `.balign 16, 0x90` in code: gas's nop padding, long nops;
# - a call or jmp in .code32: R_X86_64_PC32, not PLT32.
# feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15
	.section .head.text,"ax"
	.code32
startup_32:
	nop
	subl	$ ((_end) - startup_32), %ebx
	leal	((boot_stack_end) - startup_32)(%ebp), %esp
	movl	$(x - startup_32), %eax
	call	verify_cpu
	jmp	elsewhere
	.long	_end - startup_32
	.byte	x - 1f
1:	.word	x - 1b
	.balign 16, 0x90
	.code64
startup_64:
	leaq	((boot_stack_end) - startup_32)(%rbx), %rsp
	call	verify_cpu
	.quad	_end - .
	.byte	1
	.balign 16, 0x90
	ret
	.data
x:	.long 0
