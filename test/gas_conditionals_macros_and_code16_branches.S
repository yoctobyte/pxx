/* gas conditional assembly (.if/.ifeq/.ifdef/.ifndef/.else/.elseif/
   .endif, comparisons, && ||), quoted macro arguments, a recursive macro
   (GRUB's gdb/i386/machdep.S `ent`), .code16 indirect branches, short
   jumps in .code16, and push/pop of segment registers. .text must be
   byte-identical to gcc -c. feature-gas-conditional-assembly */
	.text
	.code16
	calll	*%eax
	call	*%bx
	jmp	*%si
	jmp	*(b)
	calll	*4(%bx)
	pushw	%ds
	popw	%es
	pushl	%fs
	push	%cs
	jmp	1f
	jne	1f
1:
	.code32
	pushw	%ss
	pop	%gs
	.code64
	push	%fs
	.set K, 3
	.if K > 2
	nop
	.else
	int3
	.endif
	.if K == 2
	int3
	.elseif K >= 3 && K < 9
	hlt
	.endif
	.ifdef K
	cld
	.endif
	.ifndef nosuch
	std
	.endif
	.ifeq K - 3
	pause
	.endif
	.if 0
	.if 1
	int3
	.endif
	.else
	clc
	.endif
	.macro ent beg end=0
	.long \beg
	.if \end-\beg > 0
	ent "(\beg+1)" \end
	.endif
	.endm
	ent 0, 3
	.if (1 <> 2) || 0
	stc
	.endif
b:	.long 0
