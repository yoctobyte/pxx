/* A global register variable on the stack pointer, Linux's
   `register unsigned long current_stack_pointer asm("rsp");` (asm.h): no
   storage and no symbol (pxx defined a global `rsp` in every object, and
   vmlinux.o's link stopped on "multiple definition of rsp"); a read is an
   address in the current frame; an asm operand names it as the kernel's
   ASM_CALL_CONSTRAINT does. The row runs it against gcc and checks the
   object has no `rsp`. */
#include <stdio.h>
register unsigned long current_stack_pointer asm("rsp");
static unsigned long probe(void)
{
    unsigned long sp = current_stack_pointer;
    unsigned long loc;
    asm volatile ("movq %%rsp, %0" : "=r"(loc) : "r"(current_stack_pointer));
    return (sp - loc) < 256 ? 1 : 1000 + (sp - loc);
}
int main(void) { printf("%lu\n", probe()); return 0; }
