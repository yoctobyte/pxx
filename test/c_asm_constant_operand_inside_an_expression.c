/* A constant operand printed bare inside an AT&T expression: `$%c1`,
   `$%c1+4`, `$%c[v]` read the "i" operand's value as gcc does. The template
   reader took %c only as a whole operand, and `$` wanted a literal number
   ("expected a number"). */
#include <stdio.h>
int main(void)
{
    int a, b, c;
    asm("movl $%c1, %0" : "=r"(a) : "i"(24));
    asm("movl $%c1+4, %0" : "=r"(b) : "i"(sizeof(long) * 3));
    asm("movl $%c[v]*2, %0" : "=r"(c) : [v] "i"(5));
    printf("%d %d %d\n", a, b, c);
    return 0;
}
