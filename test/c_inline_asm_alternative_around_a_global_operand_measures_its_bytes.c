/* An inline asm alternative around an instruction with a global operand
   measures the bytes that instruction really has.

   The shape is a kernel's alternative: an instruction, padded with `.skip`
   to the length of its replacement, and the lengths written into a table,
   as .altinstructions has them. pxx buffered a global operand as the
   absolute form (ModRM, SIB, disp32) and made it rip-relative, one byte
   shorter, only when the code was copied out, after the template's label
   arithmetic was done: the table said one byte more than the instruction
   had, and the padding was one byte short. Linux's paravirt call is this
   shape, and objtool crashed on its table in the defconfig vmlinux.o.

   Here the table is read back, the bytes are looked at through a
   `661b - .` reference as the kernel makes one, and the load is made. */
#include <stdio.h>

int pxx_g = 1234;

extern unsigned char __start_pxx_lens[];
extern int __start_pxx_where[];

int site(void)
{
	int v;

	asm volatile(
		"661:\n\t"
		"movl pxx_g(%%rip), %%eax\n"
		"662:\n\t"
		".skip -(((6651f-6641f)-(662b-661b)) > 0) * ((6651f-6641f)-(662b-661b)),0x90\n"
		"663:\n"
		".pushsection pxx_lens,\"a\"\n"
		" .byte 662b-661b, 663b-661b, 6651f-6641f\n"
		".popsection\n"
		".pushsection pxx_where,\"a\"\n"
		" .long 661b - .\n"
		".popsection\n"
		".pushsection pxx_repl,\"ax\"\n"
		"6641:\n\t"
		"movl $1, %%eax\n\t"
		"nop\n\t"
		"nop\n\t"
		"nop\n"
		"6651:\n"
		".popsection\n"
		"movl %%eax, %0\n"
		: "=r" (v) : : "rax");
	return v;
}

int main(void)
{
	unsigned char *code = (unsigned char *)__start_pxx_where + __start_pxx_where[0];
	int v = site();

	printf("%d %d %d %02x %02x %02x %02x %d\n", __start_pxx_lens[0], __start_pxx_lens[1], __start_pxx_lens[2],
	       code[0], code[1], code[6], code[7], v);
	return 0;
}
