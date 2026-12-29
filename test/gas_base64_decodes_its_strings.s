# .base64 (gas 2.43, what gcc 15 writes for a long byte array): each
# string decodes to its bytes, with one, two or no `=` of padding.
	.data
	.globl	decoded
decoded:
	.base64	"SGVsbG8=", "cHh4"
	.base64	"QQ=="
	.byte	0
