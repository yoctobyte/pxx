/* x86-64 `long double` is the x87 80-bit type in a 16-byte, 16-aligned slot,
   as gcc has it. pxx mapped it to double: sizeof 8, every struct holding one
   laid out differently from gcc's, and the bytes in memory a double's, so any
   long double crossing a real C boundary disagreed (silently). Layout, the
   80-bit bytes through a local, a global, a field, an array, a pointer, a
   return and a conversion, casts both ways (which decide how a variadic
   argument travels), and crtl's %Lf/%Le/%Lg, sscanf %Lf, strtold and
   va_arg(ap, long double). Precision is still double's (stage 2), so every
   printed value has at most 15 significant digits. Same output as gcc.
   bug-c-long-double-is-8-bytes-in-pxx-and-16-in-gcc */
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <stddef.h>

struct s { char c; long double d; int i; };
struct t { long double a[2]; char z; };
union u { long double d; char b[3]; };
long double G = 2.5L;
static long double GS;

static void hex(const char *tag, const void *p)
{
    const unsigned char *b = p;
    printf("%s", tag);
    for (int i = 9; i >= 0; i--) printf("%02x", b[i]);
    printf("\n");
}
static long double twice(long double v) { return v * 2; }
static void bump(long double *p) { *p += 1; }
static long double mix(int a, long double b, double c, long double d, int e) { return a + b + c + d + e; }
static double vsum(int n, ...)
{
    va_list ap; long double s = 0;
    va_start(ap, n);
    for (int k = 0; k < n; k++) s += va_arg(ap, long double);
    va_end(ap);
    return (double)s;
}

int main(void)
{
    long double x = 1.5L, a[3], *p = &a[1];
    struct s st = { 'a', 3.25L, 7 };
    double d = 0.5;
    char buf[64];

    printf("sz %d al %d s %d off %d %d t %d u %d\n", (int)sizeof(long double), (int)_Alignof(long double),
           (int)sizeof(struct s), (int)offsetof(struct s, d), (int)offsetof(struct s, i),
           (int)sizeof(struct t), (int)sizeof(union u));
    hex("local ", &x); hex("global ", &G); hex("field ", &st.d);
    a[0] = 0.75L; a[1] = -4.0L; a[2] = x + G;
    hex("a0 ", &a[0]); hex("a1 ", &a[1]); hex("a2 ", &a[2]);
    *p = *p * 3; hex("ptr ", p);
    GS = twice(x); hex("ret ", &GS);
    bump(&st.d); hex("bump ", &st.d);
    long double from_int = 12, fu = (unsigned long long)1 << 40;
    hex("int ", &from_int); hex("u64 ", &fu);
    printf("%lld %d %g\n", (long long)fu, (int)a[1], (double)(x < G));

    printf("%d %d %d %d\n", (int)sizeof((double)x), (int)sizeof(x * d), (int)sizeof((long double)d), (int)sizeof(1.5L));
    printf("%f %Lf | %Lf %f\n", (double)(x * 3), x, (long double)d, d);
    printf("mix %.3Lf va %.3f\n", mix(1, 2.5L, 3.25, 4.125L, 5), vsum(3, 1.5L, 2.25L, 3.125L));

    long double y = -12345.678L, z = 1e300L, third = 1.0L / 3;
    printf("%Lf %.10Lf %Le %Lg\n", third, third, y, y);
    printf("%10.3Lf|%-12.2Le|%Lg\n", y, third, z);
    snprintf(buf, sizeof buf, "%.4Lf", third * 3); printf("%s\n", buf);
    long double r = strtold("2.5e3", 0); printf("%.2Lf\n", r);
    long double sc; sscanf("7.125", "%Lf", &sc); printf("%.3Lf\n", sc);
    return 0;
}
