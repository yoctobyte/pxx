/* A comparison that is only branched on: the i386 backend jumps on the
   compare's own flags (cmp; jcc) rather than materialising 0/1 and testing
   it. Every relation, signed and unsigned, char/short/int/pointer operands,
   constants at the edges, a local as the right operand, and the loop and
   ternary forms. The printed lines are gcc -m32's. */
#include <stdio.h>

static int sel(int a, int b)
{
    int r = 0;
    if (a == b) r |= 1;
    if (a != b) r |= 2;
    if (a < b)  r |= 4;
    if (a <= b) r |= 8;
    if (a > b)  r |= 16;
    if (a >= b) r |= 32;
    return r;
}

static int selu(unsigned a, unsigned b)
{
    int r = 0;
    if (a == b) r |= 1;
    if (a != b) r |= 2;
    if (a < b)  r |= 4;
    if (a <= b) r |= 8;
    if (a > b)  r |= 16;
    if (a >= b) r |= 32;
    return r;
}

static int selc(int a)
{
    int r = 0;
    if (a < -1) r |= 1;
    if (a >= 0x7fffffff) r |= 2;
    if ((unsigned)a > 0x80000000u) r |= 4;
    if (a != -2147483647 - 1) r |= 8;
    if (a <= 127) r |= 16;
    if ((unsigned)a < 0xffffffffu) r |= 32;
    return r;
}

static int chars(signed char c, unsigned char u, short s, unsigned short w)
{
    int r = 0;
    if (c < 0) r |= 1;
    if (u > 127) r |= 2;
    if (s < -300) r |= 4;
    if (w >= 40000) r |= 8;
    if (c == (signed char)u) r |= 16;
    return r;
}

static int ptrs(const int *p, const int *q)
{
    int r = 0;
    if (p == q) r |= 1;
    if (p < q)  r |= 2;
    if (p)      r |= 4;
    if (!q)     r |= 8;
    return r;
}

int main(void)
{
    static const int v[] = { 0, 1, -1, 5, -5, 0x7fffffff, -2147483647 - 1 };
    int arr[4] = { 1, 2, 3, 4 };
    int i, j, n, k;
    unsigned h = 0;
    for (i = 0; i < 7; i++)
        for (j = 0; j < 7; j++)
            h = h * 131 + (unsigned)sel(v[i], v[j]) * 7 + (unsigned)selu((unsigned)v[i], (unsigned)v[j]);
    printf("%u\n", h);
    for (i = 0; i < 7; i++)
        printf("%d ", selc(v[i]));
    printf("\n");
    printf("%d %d %d %d\n", chars(-3, 200, -301, 40000), chars(3, 100, -300, 39999),
           chars(-56, 200, 7, 65535), chars(0, 0, 0, 0));
    printf("%d %d %d\n", ptrs(arr, arr), ptrs(arr, arr + 2), ptrs(arr + 3, 0));
    n = 0; k = 3;
    for (i = 0; i != 10; i++)
        if (i >= k) n += i;
    while (k < 40) k += k;
    printf("%d %d %d\n", n, k, n > k ? n - k : k - n);
    return 0;
}
