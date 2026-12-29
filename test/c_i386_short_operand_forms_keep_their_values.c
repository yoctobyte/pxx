/* i386: shorter forms for common operands, and the values they must keep.
   - an array index in an int local: `mov ecx, [i]; lea eax, [eax+ecx*s]`
     for 1-, 2-, 4- and 8-byte elements;
   - a statement storing through a pointer local: `mov ecx, [p]; mov [ecx], r`
     for char, short and int, and the same store used as a value;
   - a regparm call whose last argument is a constant, zero, an int local or
     a char local, loaded straight into its register;
   - a byte stored and read back (`movzx eax, al`), including a ?: whose
     other arm brings eax wider than the byte;
   - several returns sharing one epilogue, int and char results.
   Values are gcc -m32's. */
#include <stdio.h>

__attribute__((regparm(3))) static int rp3(int a, int b, int c) { return a * 100 + b * 10 + c; }
__attribute__((regparm(3))) static int rp2(int a, int b) { return a - b; }

static int idx(int n)
{
    char c[8] = "abcdefg";
    short s[6] = { 10, 20, 30, 40, 50, 60 };
    int a[5] = { 7, 14, 21, 28, 35 };
    long long w[4] = { 1LL << 40, 2, 3, -4 };
    int i = n % 4, j;
    long long sum = 0;
    for (j = 0; j < 4; j++)
        sum += w[j] + a[j] + s[j] + c[j];
    return c[i] + s[i] + a[i] + (int)(w[i] >> 20) + (int)(sum & 0xffff);
}

static void through(char *pc, short *ps, int *pi, int v)
{
    *pc = (char)v;
    *ps = (short)(v * 3);
    *pi = v * 7;
}

static int chain(int *p, int *q)
{
    int x;
    x = *p = 41;
    *q = x + 1;
    return x;
}

static int narrow(int a, int b, int c)
{
    unsigned char u;
    signed char sc;
    u = c ? 300 : (a < b);
    sc = (signed char)(a * 50);
    u += 1;
    return u * 1000 + sc;
}

static int multi(int k)
{
    if (k < 0) return -1;
    if (k == 0) return 0;
    if (k > 100) return k / 2;
    return k * 3;
}

static char mchar(int k)
{
    if (k & 1) return 'o';
    if (k > 50) return (char)(k + 200);
    return 'e';
}

int main(void)
{
    char ch = 9;
    short sh = 0;
    int in = 0, t = 4, r1, r2;
    unsigned char uc = 200;
    through(&ch, &sh, &in, t + 7);
    through(&ch, &sh, &in, in - 66);
    printf("%d %d %d %d %d\n", idx(1), idx(6), ch, sh, in);
    r1 = chain(&in, &t);
    printf("%d %d\n", r1, t);
    r1 = rp3(t, in, 5) + rp3(1, 2, 0) + rp3(t, 3, t) + rp3(2, 1, uc);
    r2 = rp2(t, 9) + rp2(9, 0) + rp2(1, t) + rp2(3, uc);
    printf("%d %d\n", r1, r2);
    printf("%d %d %d\n", narrow(1, 2, 0), narrow(3, 2, 1), narrow(2, 2, 0));
    printf("%d %d %d %d %d\n", multi(-5), multi(0), multi(300), multi(7), (int)mchar(3) + (int)mchar(60) * 1000 + (int)mchar(4) * 7);
    return 0;
}
