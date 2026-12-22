/* A function pointer as a later declarator of a local declaration:
   `rtx op = d->op0, (*gen) (rtx, rtx) = NULL;` (gcc 4.7.4 i386.c).
   bug-c-a-function-pointer-sibling-declarator-was-dropped */
#include <stdio.h>
typedef int *ip;
static ip twice(ip a, ip b) { return *a > *b ? a : b; }
int main(void)
{
    int x = 3, y = 8;
    ip op = &x, (*gen) (ip, ip) = NULL;
    gen = twice;
    printf("%d %d\n", *op, *gen(&x, &y));
    return 0;
}
