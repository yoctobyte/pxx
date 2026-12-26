/* An asm "i" operand that is the address of a global variable, a link-time
   constant, used as %c1(%rip) -- the shape of Linux's per-CPU and
   current_task reads. Compared with gcc. goal-compile-linux-tinyconfig */
#include <stdio.h>
int gv = 5;
static int sv = 9;
int f(void) { return 3; }
int main(void)
{
    int *p, *q; long r;
    asm("leaq %c1(%%rip), %0" : "=r"(p) : "i"(&gv));
    asm("leaq %c1(%%rip), %0" : "=r"(q) : "i"(&sv));
    asm("movq %1, %0" : "=r"(r) : "i"(sizeof(int) * 3));
    printf("%d %d %ld\n", *p, *q, r);
    return 0;
}
