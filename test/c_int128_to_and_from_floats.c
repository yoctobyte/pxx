/* explicit casts between __int128 and the floating types; long double keeps
   all 64 bits of its mantissa both ways */
#include <stdio.h>
typedef __int128 T; typedef unsigned __int128 U;
static void p(const char *s, T v) { printf("%s %llx %llx\n", s, (unsigned long long)(v >> 64), (unsigned long long)v); }
double d1 = 1e30, d2 = -1e25, d3 = -7.9, d4 = 9.3e18; float f1 = 3e20f, f2 = -2.5f;
long double l1 = 1e30L, l2 = -123456789012345678901234567.0L, l3 = 0.99L, l4 = 18446744073709551615.0L, l5 = -9223372036854775809.0L;
static T add(T a, T b) { return a + b; }
int main(void)
{
    p("d1", (T)d1); p("d2", (T)d2); p("d3", (T)d3); p("d4", (T)d4); p("f1", (T)f1); p("f2", (T)f2);
    p("u", (U)d1); p("div", (T)d2 / 7); p("arg", add((T)d1, (T)f1)); p("shift", (T)d1 >> 20); p("const", (T)1e30);
    p("l1", (T)l1); p("l2", (T)l2); p("l3", (T)l3); p("l4", (T)l4); p("l5", (T)l5); p("imp", l1); p("ul", (U)(l1 * 100));
    T a = ((T)0x123456789abcdefLL << 64) + 0x1122334455667788LL, n = -a, one = 1, big = (T)1 << 126;
    U u = ~(U)0, h = (U)1 << 127;
    long double x = a;
    printf("%.1Lf\n%.1Lf\n%.1Lf\n%.1Lf\n", x, (long double)n, (long double)u, (long double)h);
    printf("%.1Lf %.1Lf %.1Lf %.1Lf\n", (long double)one, (long double)-one, (long double)big, (long double)(T)0);
    printf("%.1Lf %.1Lf\n", (long double)(((T)1 << 64) + 1), (long double)(((T)1 << 65) + 3));
    printf("%d %d\n", (T)l4 == 18446744073709551615ULL, x == (long double)a);
    printf("%.17g %.9g\n", (double)n, (double)(float)a);
    return 0;
}
