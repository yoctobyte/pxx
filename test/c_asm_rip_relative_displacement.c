/* `disp(%rip)` with a number in an AT&T template: [rip+disp32], disp counted
   from the end of the instruction (Linux's _THIS_IP_ is
   `lea 0(%%rip), %0`). Distances between leas in one template, compared
   with gcc. A global by name, `g(%rip)`, still works beside it. */
#include <stdio.h>
int g = 5;
static unsigned long this_ip(void)
{
    unsigned long h;
    __asm__ ("lea 0(%%rip), %0" : "=r"(h));
    return h;
}
int main(void)
{
    unsigned long a, b, c, d; int v;
    __asm__ volatile ("leaq 0(%%rip), %0\n\tleaq -7(%%rip), %1\n\tleaq 16( %%rip ), %2\n\tleaq -0x10(%%rip), %3"
                      : "=r"(a), "=r"(b), "=r"(c), "=r"(d));
    __asm__ volatile ("movl g(%%rip), %0" : "=r"(v));
    printf("%ld %ld %ld %d %d\n", (long)(a - b), (long)(c - a), (long)(d - a), v, this_ip() != 0);
    return 0;
}
