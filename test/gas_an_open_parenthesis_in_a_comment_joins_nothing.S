/* In a .S file an open parenthesis joins the next lines only when it
   starts a function-like macro call, as in gcc. A `#` comment is the
   assembler's text and may leave one open (Linux's sha256-ssse3-asm.S:
   `# y1 = a ^ (a >> (22-13)`): pxx joined every line after it into one, up
   to and past the `.endm`, and the macro had no end.
   bug-gas-an-open-parenthesis-in-an-asm-comment-joins-the-lines-after-it */
#define TWICE(x) ((x) * 2)
	.data
.macro put v
	.byte \v	# the value (as given
.endm
	put 1		# one (of three
	put 2
	.byte TWICE(
		3)	# a real call over two lines still joins
	.byte 9
