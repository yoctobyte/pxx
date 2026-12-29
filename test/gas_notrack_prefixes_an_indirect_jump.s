# `notrack` (CET, what gcc writes for a switch's jump table under
# -fcf-protection) is the 3E prefix before the indirect jump or call.
	.text
	.globl	go
go:
	notrack jmp	*%rcx
	notrack call	*(%rax)
	ret
