/* i386: a 64-bit &, |, ^ or + with a constant whose high word is zero is
   done on the low word alone (the high word is known: zero for &, kept for
   | and ^, plus the carry for +). The values below have high words, carries
   and masks with bit 31 set, the constant on either side; the output must be
   gcc -m32's. */
#include <stdio.h>

static unsigned long long v(unsigned long long x) { return x; }   /* not folded */

int main(void)
{
    unsigned long long a = v(0x123456789abcdef0ULL), m = v(0xffffffffULL);
    long long n = (long long)v(0xfffffffffffffff0ULL);
    unsigned char c = (unsigned char)v(0x1ff);
    unsigned int u = (unsigned int)v(0xdeadbeefU);

    printf("%llx %llx %llx %llx\n", a & 0xff, a & 0xffffffffULL, a & 0x80000000ULL, 0xf0f0ULL & a);
    printf("%llx %llx %llx\n", a | 4, a | 0x80000000ULL, 0x1ULL | a);
    printf("%llx %llx %llx\n", a ^ 0xffffffffULL, a ^ 0x1ULL, 0x80000000ULL ^ a);
    printf("%llx %llx %llx %llx\n", m + 1, a + 0x7fffffffULL, a + 0xffffffffULL, 5ULL + m);
    printf("%lld %lld %lld\n", n + 3, n + 0x20, (long long)(n & 0xff));
    printf("%u %u %u %u\n", c & 0x0f, u & 0xffff, (u | 1) & 0xff, (unsigned)((u + 0x11) & 0xffffffffU));
    return 0;
}
