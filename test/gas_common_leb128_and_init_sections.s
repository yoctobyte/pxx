# .comm (COMMON, or a local .bss object after .local), .lcomm, .uleb128 and
# .sleb128 of constants and of label differences, and .init/.fini as code:
# what gcc 4.7.4 writes for libgcc. Compared with GNU as by the Makefile row.
# feature-gas-x87-for-gcc-4-7-4
	.text
	.globl	k
k:
.LFB1:
	movl	gcom(%rip), %eax
	addl	lcom(%rip), %eax
.LEHB0:
	jmp	.L1
	.p2align 4
.LEHE0:
.L1:
	ret
	.section	.init
	call	k
	.section	.fini
	call	k
	.text
	.local	lcom
	.comm	lcom,4,4
	.comm	gcom,40,32
	.lcomm	lc2,16
	.section	.gcc_except_table,"a",@progbits
	.uleb128 .LEHB0-.LFB1
	.uleb128 .LEHE0-.LEHB0
	.uleb128 0
	.uleb128 300
	.uleb128 624485
	.sleb128 -1
	.sleb128 -129
	.sleb128 63
	.sleb128 64
	.sleb128 .LFB1-.LEHE0
