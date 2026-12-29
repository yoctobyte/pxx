/* 08.5 is a float, not an octal constant */
#include <stdio.h>
int main(void)
{
    printf("%g %d %g %g %g %g %d\n", 08.5, 017, 09e1, 017.5, 00.25, 0008., 0);
    return 0;
}
