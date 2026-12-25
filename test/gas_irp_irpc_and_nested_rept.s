# .irp and .irpc, as Linux's entry code and asm headers use them, a .rept
# inside a .rept, and macro arguments by name (UNWIND_HINT type=...). feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15
	.text
	.globl	f
f:
	.irp reg, rax, rcx, rdx
	pushq	%\reg
	.endr
	.irp reg rbx rsi
	popq	%\reg
	.endr
	.irp n,0,8,16
	movq	\n(%rsp), %rax
	.endr
	.irpc c, 0123
	movl	$\c, %eax
	.endr
	# nested: .irp in .irp
	.irp a, 1, 2
	.irp b, 3, 4
	movl	$(\a * 10 + \b), %ecx
	.endr
	.endr
	# no values: the body once
	.irp x
	nop
	.endr
	# .rept in .rept: 2 x 3
	.rept 2
	.rept 3
	incl	%eax
	.endr
	ret
	.endr
	# .irp in a macro
	.macro save regs:vararg
	.irp r, \regs
	pushq	%\r
	.endr
	.endm
	save r8, r9, r10
	ret
	# arguments by name, and mixed with positional ones
	.macro hint type:req sp_reg=0 sp_offset=0
	.byte \type, \sp_reg, \sp_offset
	.endm
	hint type=1
	hint type=2 sp_offset=8
	hint 3, 4, 5
	hint sp_reg=7, type=6
	hint type=(1+2), sp_offset=-8
	# string conditionals in a macro (Linux: `.ifc \reg,%rsp`)
	.macro pick reg, opt
	.ifc \reg,%rax
	.byte 0x11
	.else
	.byte 0x22
	.endif
	.ifnc "\reg","%rcx"
	.byte 0x33
	.endif
	.ifb \opt
	.byte 0x44
	.endif
	.ifnb \opt
	.byte \opt
	.endif
	.endm
	pick %rax
	pick %rcx, 0x55
	pick %rdx
	.ifgt 3-2
	.byte 0x66
	.endif
	.iflt 3-2
	.byte 0x77
	.endif
