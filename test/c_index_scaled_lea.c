/* An array element of 2, 4 or 8 bytes is addressed with one scaled lea
   (lea rax, [rax+rcx*S] or [rcx+rax*S]), not shl/imul + add; a leaf index,
   a computed one, a negative one, and a 1-byte and 12-byte element that keep
   the old form. Output matches gcc.
   feature-c-toybox-size-gap-literal-headers-call-realign-no-regalloc */
#include <stdio.h>
struct t { int a, b, c; };
static long L[8]; static int I[8]; static short H[8]; static char C[8]; static struct t T[4];
long idx_sum(int k, long *p)
{
    long s = 0;
    int i;
    for (i = 0; i < 8; i++) { L[i] = i * 1000L; I[i] = -i; H[i] = (short)(i * 3); C[i] = (char)i; }
    for (i = 0; i < 4; i++) T[i].b = i * 7;
    s += L[k] + I[k] + H[k] + C[k] + T[k & 3].b;
    s += L[k * 2 - 3] + I[(k + 1) & 7] + H[k ^ 1];
    s += p[-1] + p[k - 4];
    return s;
}
int main(void)
{
    printf("%ld %ld\n", idx_sum(3, &L[5]), idx_sum(5, &L[6]));
    return 0;
}
