/* An asm operand that holds an asm of its own, in a statement expression:
   Linux's mask_user_address takes "r"(runtime_const_ptr(USER_PTR_MAX)).
   Parsing the inner asm reset the outer block's operands and template, so
   the outer asm read another block's operands: strnlen_user got a code
   address as the user pointer and exec failed with -EINVAL. Printed in
   hex: a user address passes, a kernel one is clamped, and a two-input
   asm adds its inner constant. */
#include <stdio.h>
#define runtime_const_ptr(sym) ({ unsigned long __ret; asm("movabs $0x00007ffffffff000,%0\n1:" : "=r"(__ret)); __ret; })
static inline unsigned long mask_user_address(unsigned long ptr)
{
    unsigned long ret;
    asm("cmp %1,%0\n\tcmova %1,%0" : "=r"(ret) : "r"(runtime_const_ptr(USER_PTR_MAX)), "0"(ptr));
    return ret;
}
static inline unsigned long two_inputs(unsigned long a)
{
    unsigned long ret;
    asm("lea (%1,%2), %0" : "=r"(ret) : "r"(({ unsigned long t; asm("mov $5, %0" : "=r"(t)); t; })), "r"(a));
    return ret;
}
int main(void)
{
    volatile unsigned long p = 0x7ffd1234, k = 0xffff888000001000UL;
    printf("%lx %lx %lx\n", mask_user_address(p), mask_user_address(k), two_inputs(p));
    return 0;
}
