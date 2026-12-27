/* A matching constraint by name, `"[sum]" (rest)`: the input shares the
   output declared [sum]. Linux's csum_ipv6_magic
   (arch/x86/lib/csum-wrappers_64.c). */
#include <stdio.h>
static unsigned long sum4(const unsigned long *a, unsigned long rest)
{
    unsigned long sum64;
    asm("addq (%[saddr]),%[sum]\n\tadcq 8(%[saddr]),%[sum]\n\tadcq $0,%[sum]"
        : [sum] "=r" (sum64)
        : "[sum]" (rest), [saddr] "r" (a) : "memory");
    return sum64;
}
int main(void)
{
    unsigned long v[3] = { 0xffffffffffffffffUL, 5, 9 };
    printf("%lu %lu\n", sum4(v, 3), sum4(v + 1, 7));
    return 0;
}
