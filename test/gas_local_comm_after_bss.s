# A local common (.local + .comm, or .lcomm) goes after all of .bss the
# file writes, wherever it is declared, as gas places it (gcc's
# `static int x;` before other .bss: Linux 6.18 arch/x86/boot/cpuflags.c),
# with its size in the symbol table. Against as --32: code, relocations, nm -S.
# feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15
	.text
	.local	flags
	.comm	flags,1,1
	.lcomm	buf,6
	movb	$1, flags
	movw	$2, buf+4
	movl	$vendor, %eax
	.bss
	.align 4
vendor:	.zero 12
	.align 32
cpu:	.zero 100
	.text
	.local	late
	.comm	late,8,8
	movl	late+4, %eax
	movb	flags, %al
