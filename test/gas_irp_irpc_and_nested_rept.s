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
	# arguments split at blanks too (Linux's getuser.S `UACCESS movzbl (%rax),%edx`)
	.macro three op, src, dst
	\op	\src, \dst
	.endm
	three movzbl (%rax),%edx
	three movl, 4(%rdi), %ecx
	.macro kw a=0 b=0 c=0
	.byte \a, \b, \c
	.endm
	kw 1, b=2 c=3
	kw 1 + 2, c=4
	# register aliases (sha256-ssse3-asm.S `X0 = %xmm4`, rotated)
	X0 = %xmm4
	X1 = %xmm5
	R1 = %rax
	movdqa	X0, X1
	X_ = X0
	X0 = X1
	X1 = X_
	movdqa	X0, X1
	movq	(R1), X0
	# C's suffixes on numbers
	andl	$0x0700a169U, %edx
	movl	$10UL, %eax
	# registers compared in .if (Linux's calling.h `.if \reg == %rsp`)
	.macro isrsp reg
	.if \reg == %rsp
	.byte 0x01
	.else
	.byte 0x02
	.endif
	.endm
	isrsp %rsp
	isrsp %rax
	.if %rax != %rbx
	.byte 0x03
	.endif
	# code in a data section (la57toggle.S's trampoline in .rodata)
	.section .rodata, "a", @progbits
	pushq	%r15
	movl	$1, %eax
	.text
	movl	x86_pred_cmd (% rip), %eax
	# a body line that brings several statements, a default with blanks in
	# parentheses, a numeric label with a blank before its colon
	.macro alt2 old, new1, f1
	\old ; .byte \f1 ; \new1
	.endm
	.macro fill reg:req nr:req f=(((1 << 0) << 16) | (( 3*32+21)))
	alt2 "jmp 1f", "mov $(\nr/2), \reg; 771: nop; dec \reg; jnz 771b", 7
	.long \f
1:
	.endm
	fill %rax, 32
	.rept 2
0 :
	.byte 0x6a
	jmp	0b
	.endr
