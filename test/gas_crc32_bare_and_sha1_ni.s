# crc32 without a suffix takes its size from a register source (Linux's
# lib/crc/x86/crc32c-3way.S), and SHA-1's SHA-NI instructions
# (lib/crypto/x86/sha1-ni-asm.S). feature-nodisx-linux-recipe
	.text
	crc32	%rax, %rdi
	crc32	%eax, %r9d
	crc32	%cx, %edx
	crc32	%bl, %esi
	crc32	%r10, %r11
	sha1nexte	%xmm1, %xmm2
	sha1nexte	16(%rdi), %xmm9
	sha1msg1	%xmm3, %xmm4
	sha1msg2	%xmm12, %xmm5
	sha1rnds4	$0, %xmm1, %xmm2
	sha1rnds4	$3, (%rsi), %xmm10
	ret
