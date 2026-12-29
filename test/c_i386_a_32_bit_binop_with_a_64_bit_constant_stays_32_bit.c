/* A binop of 32-bit type whose constant operand is 64-bit -- the C
   frontend's own unsigned wrap mask, `(x + 3) & 0xffffffff` -- is computed
   in 32 bits on i386: its value is its low word. Results wrap exactly as
   gcc -m32's; the 64-bit typed ones beside them must not be narrowed. */
#include <stdio.h>

static unsigned round4(unsigned x) { return (x + 3) & ~3u; }
static unsigned wrap_add(unsigned x) { return x + 0xfffffff0u; }
static unsigned wrap_mul(unsigned x) { return x * 0x9e3779b1u; }
static unsigned mix(unsigned a, unsigned b) { return ((a ^ b) | 0x80000000u) - (a & 0xffu); }
static int signed_ops(int a, int b) { return (a - b) * 3 + (a | 1); }
static unsigned long long wide_add(unsigned x) { return x + 0x100000000ULL; }
static long long wide_mix(int a) { return (long long)a * 0x10000LL + 0xffffffffLL; }
static unsigned char narrow8(unsigned char c) { return (unsigned char)(c + 0xf0u); }
static unsigned short narrow16(unsigned short s) { return (unsigned short)((s | 0x8000u) + 0x9000u); }

int main(void)
{
    volatile unsigned v = 0xfffffffeu;
    unsigned x = v;
    printf("%u %u %u %u\n", round4(x), round4(13), wrap_add(x), wrap_add(5));
    printf("%u %u %u\n", wrap_mul(x), wrap_mul(77), mix(x, 0x1234u));
    printf("%d %d\n", signed_ops(-7, 2147483000), signed_ops(100, -3));
    printf("%llu %lld %lld\n", wide_add(x), wide_mix(-5), wide_mix(40000));
    printf("%u %u\n", narrow8(0x20), narrow16(0x1234));
    return 0;
}
