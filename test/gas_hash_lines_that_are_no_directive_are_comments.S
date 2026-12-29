/* In a .S file a `#` line that names no preprocessor directive is the
   assembler's comment: gcc's assembler-with-cpp passes it on and gas skips
   it. Linux's verify_cpu.S has such lines; pxx refused them as invalid
   directives. `pxx --dump-pp` of a .S prints the preprocessed text (as
   gcc -E does for a linker script, vmlinux.lds.S) and makes no object. */
#define WIDTH 5
# only the bytes below count; this line is a comment
#   so is this one, after spaces
	.data
	.byte WIDTH, WIDTH + 1
# 64-bit only
	.byte 7
