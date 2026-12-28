/* __builtin_constant_p of a string literal is 1, as gcc has it; of a
   variable 0, of an integer constant 1. Linux's fortified string helpers
   test __builtin_constant_p(str). */
#include <stdio.h>
int main(void)
{
    int v = 3;
    const char *p = "x";
    printf("%d %d %d %d\n", __builtin_constant_p("abc"), __builtin_constant_p(3), __builtin_constant_p(v), __builtin_constant_p(p));
    return 0;
}
