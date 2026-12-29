/* i386 inline asm with GNU numeric local labels: `N:` defined, `Nb` the
   nearest definition before, `Nf` the nearest after, the same number
   defined twice in one template, and two templates that both use 1:.
   Linux's asm/segment.h (pulled into the 16-bit setup) writes them. The
   printed line is gcc -m32's. */
#include <stdio.h>

static int count_down(int n)
{
    int r;
    asm volatile("xorl %0, %0\n"
                 "1:\tincl %0\n\t"
                 "decl %1\n\t"
                 "jnz 1b\n\t"
                 "jmp 2f\n\t"
                 "addl $1000, %0\n"
                 "2:"
                 : "=&r" (r), "+r" (n));
    return r;
}

static int twice(int x)
{
    /* 1: twice: the first jz 1f goes to the first 1:, the jmp 1f after
       it to the second, and 1b at the end back to the second */
    asm volatile("testl %0, %0\n\t"
                 "jz 1f\n\t"
                 "addl $10, %0\n"
                 "1:\taddl $1, %0\n\t"
                 "cmpl $5, %0\n\t"
                 "jl 1f\n\t"
                 "addl $100, %0\n"
                 "1:\tcmpl $3, %0\n\t"
                 "jge 3f\n\t"
                 "addl $1, %0\n\t"
                 "jmp 1b\n"
                 "3:"
                 : "+r" (x));
    return x;
}

int main(void)
{
    printf("%d %d %d %d %d %d\n", count_down(1), count_down(7),
           twice(0), twice(-20), twice(2), twice(-1));
    return 0;
}
