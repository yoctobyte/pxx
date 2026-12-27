/* A static function whose asm takes a parameter as an "i" operand: each
   call with literal arguments calls its own copy with the argument in place
   (gcc inlines). The calls differ only in their numbers, which must give
   different copies; a call with a variable for a non-"i" parameter is fine.
   Also "i"(&global[N]) and "i"(&((const char *)g.member)[N]): an address
   inside a global with a constant offset. */
#include <stdio.h>
unsigned char caps[8] = { 0x10, 0x02, 0, 0, 0, 0, 0, 0x80 };
struct cpuinfo { int a; unsigned x86_capability[4]; };
struct cpuinfo cpu = { 7, { 0x10, 0x200, 0, 0x80000000u } };

static inline __attribute__((always_inline)) int has(unsigned short bit)
{
    int r;
    asm("movzbl %c[cap](%%rip), %0\n\t"
        "andl %[mask], %0"
        : "=r"(r)
        : [cap] "i"(&caps[bit >> 3]), [mask] "i"(1 << (bit & 7)));
    return r != 0;
}
static inline __attribute__((always_inline)) int has2(unsigned short bit)
{
    int r;
    asm("movzbl %c[cap](%%rip), %0\n\t"
        "andl %[mask], %0"
        : "=r"(r)
        : [mask] "i"(1 << (bit & 7)),
          [cap] "i"(&((const char *)cpu.x86_capability)[bit >> 3]));
    return r != 0;
}
static inline __attribute__((always_inline)) long addk(long x, int k)
{
    long r = x;
    asm("addq %1, %0" : "+r"(r) : "i"(k * 3));
    return r;
}
int main(void)
{
    int v = 5;
    printf("%d %d %d %d %d\n", has(( 0*8+ 4)), has(( 0*8+ 3)), has(9), has(63), has(62));
    printf("%d %d %d %d %d\n", has2(( 0*32+ 4)), has2(( 0*32+ 3)), has2(( 1*32+ 9)),
           has2(( 3*32+31)), has2(( 3*32+30)));
    printf("%ld %ld %ld\n", addk(v, 2), addk(10, 2), addk(v, -1));
    return 0;
}
