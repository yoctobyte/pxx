/* A constraint that is a SET of fixed registers, "bdS" (any of bx, dx, si:
   Linux's arch/x86/boot/video.c), takes the first one no earlier operand
   has fixed. A later operand fixing the same register is not looked ahead
   to (pxx refuses that clash; gcc would choose around it). */
#include <stdio.h>
int main(void)
{
    unsigned long d = 1, c = 2, r1, r2;
    unsigned long seg = 40;
    asm("movq %2, %0" : "=D"(r1), "+c"(c) : "bdS"(seg));
    asm("leaq 2(%2), %0" : "=a"(r2) : "b"(seg), "bdS"(d));
    printf("%lu %lu %lu\n", r1, r2, c);
    return 0;
}
