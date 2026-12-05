/* aarch64 `long double` is IEEE binary128 in a 16-byte, 16-aligned slot, as
   gcc and clang have it (AAPCS64). pxx mapped it to double: sizeof 8, every
   struct holding one laid out differently, and a double's bytes where the
   other side reads 16. Layout, the binary128 bytes through a local, a global,
   a field, an array, a pointer, a return, integer conversions and a
   subnormal; calls (q registers, the stack past eight of them, through a
   pointer), an HFA of long doubles by value, va_arg(ap, long double) and of
   that HFA past the register bank, and crtl's %Lf/%Le/%Lg, sscanf %Lf and
   strtold. Precision is still double's (stage 2 of the ticket), so every value
   here is exact in a double and the low 60 bits of every pattern are zero.
   riscv32 (soft-float ILP32) has the same 16/16 binary128 slot and runs the
   same source against the same expected output.
   bug-c-long-double-is-8-bytes-in-pxx-and-16-in-gcc */
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <stddef.h>

struct s { char c; long double d; int i; };
struct t { long double a[2]; char z; };
union u { long double d; char b[3]; };
struct P { long double a, b; };
long double G = 2.5L;
static long double GS;

static void hex(const char *tag, const void *p)
{
    const unsigned char *b = p;
    printf("%s", tag);
    for (int i = 15; i >= 0; i--) printf("%02x", b[i]);
    printf("\n");
}
static long double twice(long double v) { return v * 2; }
static void bump(long double *p) { *p += 1; }
static long double mix(int a, long double b, double c, long double d, int e) { return a + b + c + d + e; }
static long double nine(long double a, long double b, long double c, long double d, long double e,
                        long double f, long double g, long double h, long double i9) { return a + b + c + d + e + f + g + h + i9 * 100; }
static long double (*fp)(long double) = twice;
static long double sump(struct P p) { return p.a + p.b; }
static long double late(double a, double b, double c, double d, double e, double f, double g,
                        struct P p, int k, struct P q) { return a + b + c + d + e + f + g + p.b + k * q.a; }
static double vsum(int n, ...)
{
    va_list ap; long double s = 0;
    va_start(ap, n);
    for (int k = 0; k < n; k++) s += va_arg(ap, long double);
    va_end(ap);
    return (double)s;
}
static double vsump(int n, ...)
{
    va_list ap; long double s = 0;
    va_start(ap, n);
    for (int k = 0; k < n; k++) { struct P p = va_arg(ap, struct P); s += p.a - p.b; }
    va_end(ap);
    return (double)s;
}

int main(void)
{
    long double x = 1.5L, a[3], *p = &a[1];
    struct s st = { 'a', 3.25L, 7 };
    struct P pp = { 1.25L, -0.5L }, pq = { 8.0L, 2.0L };
    char buf[64];

    printf("sz %d al %d s %d off %d %d t %d u %d P %d\n", (int)sizeof(long double), (int)_Alignof(long double),
           (int)sizeof(struct s), (int)offsetof(struct s, d), (int)offsetof(struct s, i),
           (int)sizeof(struct t), (int)sizeof(union u), (int)sizeof(struct P));
    hex("local ", &x); hex("global ", &G); hex("field ", &st.d);
    a[0] = 0.75L; a[1] = -4.0L; a[2] = x + G;
    hex("a0 ", &a[0]); hex("a1 ", &a[1]); hex("a2 ", &a[2]);
    *p = *p * 3; hex("ptr ", p);
    GS = twice(x); hex("ret ", &GS);
    bump(&st.d); hex("bump ", &st.d);
    long double from_int = 12, fu = (unsigned long long)1 << 40, tiny = 4.9406564584124654e-324, big = 1e308;
    hex("int ", &from_int); hex("u64 ", &fu); hex("tiny ", &tiny); hex("big ", &big);
    printf("%lld %d %g %g %g\n", (long long)fu, (int)a[1], (double)(x < G), (double)tiny, (double)(big * 10));

    printf("%d %d %d %d\n", (int)sizeof((double)x), (int)sizeof(x * 0.5), (int)sizeof((long double)0.5), (int)sizeof(1.5L));
    printf("mix %.3Lf nine %.3Lf fp %.3Lf\n", mix(1, 2.5L, 3.25, 4.125L, 5), nine(1, 2, 3, 4, 5, 6, 7, 8, 0.5L), fp(0.25L));
    printf("sump %.3Lf late %.3Lf %.3Lf\n", sump(pp), late(1, 2, 3, 4, 5, 6, 7, pp, 0, pq), late(1, 2, 3, 4, 5, 6, 7, pp, 1, pq));
    printf("va %.3f vap %.3f %.3f\n", vsum(3, 1.5L, 2.25L, 3.125L), vsum(10, 1.0L, 2.0L, 3.0L, 4.0L, 5.0L, 6.0L, 7.0L, 8.0L, 9.0L, 10.5L),
           vsump(5, pp, pq, pp, pq, pp));

    long double y = -12345.678L, z = 1e300L, third = 1.0L / 3;
    printf("%Lf %.10Lf %Le %Lg|%d %Lf\n", third, third, y, y, 7, x);
    printf("%10.3Lf|%-12.2Le|%Lg\n", y, third, z);
    snprintf(buf, sizeof buf, "%.4Lf", third * 3); printf("%s\n", buf);
    long double r = strtold("2.5e3", 0); printf("%.2Lf\n", r);
    long double sc; sscanf("7.125", "%Lf", &sc); printf("%.3Lf\n", sc);
    return 0;
}
