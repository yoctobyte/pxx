# A global constant (`.globl z_input_len; z_input_len = N`, what Linux
# 6.18's mkpiggy writes into compressed/piggy.S) is an absolute symbol in
# the object, as gas writes it: boot/zoffset.h reads it from nm.
# feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15
	.section ".rodata..compressed","a",@progbits
	.globl z_input_len
z_input_len = 631340
	.globl z_output_len
z_output_len = 9169280
local_const = 7
	.globl input_data
input_data:
	.long z_input_len, local_const
