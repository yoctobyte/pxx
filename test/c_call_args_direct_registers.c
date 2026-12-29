/* A C call's simple register arguments (constants, plain locals and by-value
   parameters whose address is never taken, addresses of locals) load straight
   into their SysV registers, after the other arguments are popped. Every
   width and signedness, constants at the encoding boundaries, a mix with
   call-bearing siblings, stack arguments, variadic calls, a struct returned
   through a hidden pointer, and an address-taken local that stays on the old
   path. Same output as gcc.
   feature-c-toybox-size-gap-literal-headers-call-realign-no-regalloc */
#include <stdio.h>
#include <string.h>

struct big { long a, b, c, d; };
struct pair { int x, y; };

static int counter;

static long bump(long v) { counter++; return v * 10; }

static long six(long a, long b, long c, long d, long e, long f)
{
    return a + 2 * b + 3 * c + 4 * d + 5 * e + 6 * f;
}

static long eight(long a, long b, long c, long d, long e, long f, long g, long h)
{
    return a - b + c - d + e - f + g - h;
}

static void widths(signed char sc, unsigned char uc, short ss, unsigned short us,
                   int si, unsigned ui)
{
    printf("widths %d %u %d %u %d %u\n", sc, uc, ss, us, si, ui);
}

static void longs(long l, unsigned long ul, long long ll, unsigned long long ull)
{
    printf("longs %ld %lu %lld %llu\n", l, ul, ll, ull);
}

static void consts(long a, long b, long c, long d, long e, long f)
{
    printf("consts %ld %ld %ld %ld %ld %ld\n", a, b, c, d, e, f);
}

static int sum_pair(struct pair *p, int k) { return p->x + p->y + k; }

static struct big make_big(long a, long b, int c)
{
    struct big r;
    r.a = a; r.b = b; r.c = c; r.d = a + b + c;
    return r;
}

static void set_via(int *p, int v) { *p = v; }

static long passthrough(long a, int b, char *s, unsigned char c)
{
    printf("pass %ld %d %s %u\n", a, b, s, c);
    return a + b + c;
}

int main(void)
{
    /* two values each: a local set to one constant is folded into the call */
    signed char sc = 1;
    unsigned char uc = 1;
    short ss = 1;
    unsigned short us = 1;
    int si = 1;
    unsigned ui = 1;
    long l = -9000000000L;
    unsigned long ul = 18000000000000000000UL;
    long long ll = -1;
    unsigned long long ull = 0xFFFFFFFFULL;
    struct pair pr;
    char buf[16];
    int taken = 3;
    long a = 1, b = 2;
    struct big bg;

    sc = -5; uc = 250; ss = -30000; us = 65000; si = -123456; ui = 4000000000u;
    pr.x = 4; pr.y = 5;
    strcpy(buf, "hello");

    widths(sc, uc, ss, us, si, ui);
    longs(l, ul, ll, ull);
    consts(0, 1, -1, 0xFFFFFFFFL, 0x7FFFFFFFL, -2147483648L);
    consts(0x100000000L, -2147483649L, 0x7FFFFFFFFFFFFFFFL, 255, 65535, 4294967296L);
    printf("six %ld\n", six(a, bump(b), 3, b, bump(a), 0));
    printf("eight %ld\n", eight(a, b, bump(3), 4, a, bump(b), 7, b));
    printf("pair %d\n", sum_pair(&pr, si));
    printf("pass %ld\n", passthrough(l, si, buf, uc));
    bg = make_big(a, bump(b), si);
    printf("big %ld %ld %ld %ld\n", bg.a, bg.b, bg.c, bg.d);
    set_via(&taken, 9);
    printf("taken %d %d\n", taken, sum_pair(&pr, taken));
    printf("mixed %d %s %ld %u %d %ld\n", si, buf, l, ui, sc, bump(a));
    printf("counter %d\n", counter);
    return 0;
}
