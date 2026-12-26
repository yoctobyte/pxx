/* A function-scope static whose initialiser names a global declared above
   it is legal: pxx replays such initialisers in __pxx_c_main_init, out of
   source order, and the use-before-declaration check must not see that
   replay as a use (cpp17/deep_macro_nesting tripped it).
   bug-c-use-before-declaration-accepted */
#include <stdio.h>
static int n[4];
int main(void)
{
    static int *p = &n[2];
    static int *q[2] = { &n[0], &n[3] };
    n[2] = 5; n[0] = 1; n[3] = 9;
    printf("%d %d %d\n", *p, *q[0], *q[1]);
    return 0;
}
