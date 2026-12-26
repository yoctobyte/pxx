/* An asm "i" operand that is the address of a global variable, a link-time
   constant, used as %c1(%rip) -- the shape of Linux's per-CPU and
   current_task reads -- %a1 (gcc prints `var(%rip)`), %P1, and the
   kernel's `"i"(&(var))` spelling. Compared with gcc. goal-compile-linux-tinyconfig */
#include <stdio.h>
int gv = 5;
static int sv = 9;
long lv = 123456789012L;
int f(void) { return 3; }
int main(void)
{
    int *p, *q; long r;
    asm("leaq %c1(%%rip), %0" : "=r"(p) : "i"(&gv));
    asm("leaq %c1(%%rip), %0" : "=r"(q) : "i"(&sv));
    asm("movq %1, %0" : "=r"(r) : "i"(sizeof(int) * 3));
    long a, b;
    asm("movq %a[var], %[val]" : [val] "=r"(a) : [var] "i"(&(lv)));
    asm("leaq %P1(%%rip), %0" : "=r"(p) : "i"(&gv));
    asm("movl %a1, %k0" : "=r"(b) : "i"(&sv));
    printf("%d %d %ld %ld %d %ld\n", *q, *p, r, a, *p, b);
    return 0;
}
