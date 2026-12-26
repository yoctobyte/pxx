/* aarch64: a call whose arguments are all pure loads its symbol arguments
   straight into x0..x7 (and the stack words past them) at the end, as it
   does constants; with a call or a store among the arguments every one goes
   through its temp in order. Locals, parameters, globals of each width and
   sign, a pointer, and ten arguments so two go on the stack.
   feature-aarch64-kernel-mode-codegen */
#include <stdio.h>

int gi = -5;
unsigned short gus = 65000;
signed char gsc = -100;
long gl = 1L << 40;
static int counter;

static int bump(void) { return ++counter; }

static long ten(int a, unsigned short b, signed char c, long d, int *e,
                int f, int g, long h, int i, long j)
{
    return a + b + c + d + *e + f * 2 + g * 3 + h + i * 5 + j * 7;
}

static int three(int a, int b, int c) { return a * 100 + b * 10 + c; }

int main(void)
{
    int x = 3, y = 4;
    long z = -9;
    int *p = &x;
    printf("%ld\n", ten(gi, gus, gsc, gl, p, x, y, z, x, gl));
    printf("%d\n", three(x, y, 5));
    /* impure: a call among the arguments, so every one takes its temp
       (C leaves the order unspecified: none of these reads counter) */
    printf("%d\n", three(x, bump(), y));
    printf("%d\n", three(bump(), y, x));
    printf("%ld\n", ten(x, gus, gsc, z, &y, bump(), y, gl, x, z));
    printf("%d\n", counter);
    return 0;
}
