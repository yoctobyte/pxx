/* Several returns in one function: on i386 at -O1 and up the second and
   later ones jump to the first one's epilogue, and a body that ends in a
   return has no fall-through epilogue after it. Each return kind is here:
   int, char, long long (edx:eax), double and float (st0), a struct
   (hidden pointer), void, a return from inside a loop and a switch, and
   one from deep inside an expression's pushed temporaries. The printed
   lines are gcc -m32's. */
#include <stdio.h>

struct pair { int a, b, c; };

static int classify(int x)
{
    if (x < 0) return -1;
    if (x == 0) return 0;
    if (x < 10) return 1;
    if (x < 100) return 2;
    return 3;
}

static char grade(int x)
{
    switch (x / 10) {
    case 10: case 9: return 'A';
    case 8: return 'B';
    case 7: return 'C';
    default: break;
    }
    if (x < 0) return '?';
    return 'F';
}

static long long wide(int x)
{
    if (x & 1) return 0x123456789abcdef0LL + x;
    if (x & 2) return -((long long)x << 40);
    return (long long)x * 1000000007LL;
}

static double dbl(int x)
{
    if (x > 5) return x * 0.5;
    if (x < -5) return -1.25;
    return 3.0 + x;
}

static float flt(int x)
{
    if (x) return 0.75f * x;
    return -2.5f;
}

static struct pair mk(int x)
{
    struct pair p = { x, x * 2, x * 3 };
    struct pair q = { -1, -2, -3 };
    if (x > 2) return p;
    if (x < 0) return q;
    p.c = 99;
    return p;
}

static int found;
static void find(const int *v, int n, int want)
{
    int i;
    for (i = 0; i < n; i++)
        if (v[i] == want) { found = i; return; }
    found = -1;
}

static int first_over(const int *v, int n, int lim)
{
    int i;
    for (i = 0; i < n; i++) {
        if (v[i] > lim) return i;
        if (v[i] < -lim) return -i - 100;
    }
    return n + 1000;
}

static int nested(int a, int b, int c)
{
    if (a) return (a + (b * (c + (a ? classify(b) : 0)))) - (b - c);
    if (b) return b * c + first_over(&c, 1, b);
    return c;
}

int main(void)
{
    static const int v[] = { 3, -7, 12, 0, 55, 101, -400 };
    int i;
    struct pair p;
    for (i = 0; i < 7; i++)
        printf("%d%c ", classify(v[i]), grade(v[i] < 0 ? v[i] : v[i] % 101));
    printf("\n");
    for (i = 0; i < 4; i++)
        printf("%lld ", wide(i + 5));
    printf("\n");
    printf("%g %g %g %g %g\n", dbl(8), dbl(-9), dbl(1), (double)flt(4), (double)flt(0));
    p = mk(5); printf("%d %d %d ", p.a, p.b, p.c);
    p = mk(-3); printf("%d %d %d ", p.a, p.b, p.c);
    p = mk(1); printf("%d %d %d\n", p.a, p.b, p.c);
    find(v, 7, 55); printf("%d ", found);
    find(v, 7, 56); printf("%d ", found);
    printf("%d %d %d\n", first_over(v, 7, 50), first_over(v, 7, 5), first_over(v, 7, 1000));
    printf("%d %d %d\n", nested(2, 30, 4), nested(0, 3, 9), nested(0, 0, 77));
    return 0;
}
