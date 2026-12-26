/* An always_inline helper whose asm "i" operand is a parameter -- Linux's
   rip_rel_ptr in asm.h, which every kernel file includes -- cannot be
   compiled by pxx, which does not inline. gcc only minds where it is
   called; so does pxx now: the refusal waits for DCE and fires only if the
   body is kept (c_asm_immediate_not_constant_fail is the called case).
   goal-compile-linux-tinyconfig */
#include <stdio.h>
static inline __attribute__((always_inline)) void *rrp(void *p)
{
    __asm__("leaq %c1(%%rip), %0" : "=r"(p) : "i"(p));
    return p;
}
int main(void) { printf("ok\n"); return 0; }
