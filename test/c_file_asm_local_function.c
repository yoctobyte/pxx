/* File-scope asm defining a LOCAL function, `.type f, @function` and its
   label with no .globl, that C calls through an extern declaration (Linux's
   int3_magic in arch/x86/kernel/alternative.c). It is a routine with
   internal linkage: a local symbol in the object. */
#include <stdio.h>
extern void set_one(unsigned int *ptr);
asm(
"	.pushsection	.text, \"ax\", @progbits\n"
"	.type		set_one, @function\n"
"set_one:\n"
"	movl	$1, (%rdi)\n"
"	ret\n"
"	.size		set_one, .-set_one\n"
"	.popsection\n"
);
int main(void)
{
    unsigned int v = 7;
    set_one(&v);
    printf("%u %d\n", v, (void (*)(unsigned int *))&set_one != 0);
    return 0;
}
