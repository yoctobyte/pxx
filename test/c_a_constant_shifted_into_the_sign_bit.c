/* A small type or an int shifted into bit 31 is negative, also when the
   optimizer folds the shift: `unsigned char v = 200; v << 24` was positive at -O2.
   bug-c-a-folded-shift-into-the-sign-bit-is-positive */
#include <stdio.h>
#define N __attribute__((noinline)) static
typedef unsigned short W; typedef unsigned char B;
N int a1(void) { W v = 84; return 11 > v << 25; }
N int a2(void) { W v = 84; int p = 0, i = 0; while (i < 5) { p = 11 > v << 25; i++; } return p; }
N int a3(W v) { return 11 > v << 25; }
N int a4(W v) { int p = 0, i = 0; while (i < 5) { p = 11 > v << 25; i++; } return p; }
N int a5(B v) { int p = 0, i = 0; while (i < 5) { p = v << 24 < i; i++; } return p; }
N int a6(B v) { if (v << 24 < 0) return 1; return 2; }
N long long a7(W v) { return v << 16; }
N long long a8(void) { W v = 0x8000; return v << 16; }
N long long a9(void) { B v = 200; long long s = 0; for (int i = 0; i < 3; i++) s += v << 24; return s; }
N int b1(W v, int n) { return v << n < 0; }
N int b2(W v, int n) { int r = 0; for (int i = 0; i < 3; i++) r += v << n < i; return r; }
N double b3(B v) { return v << 24; }
N int b4(W v) { return (v << 16) / 3; }
N int b5(W v) { return (v << 16) % 1000 > 0; }
N int b6(W v) { return (v << 16) >> 20; }
N long long b7(W v, B b) { return (v << 16 | b) + 1ll; }
N int b8(W v) { switch (v << 16) { case -2147483647 - 1: return 1; default: return 0; } }
N int b9(W *p, int i) { return p[i] << 16 < 0 ? 5 : 6; }
struct S { B b; W w:12; int n:4; }; N int c1(struct S *s) { return s->b << 24 < 0; } N int c2(struct S *s) { return s->w << 20 < 0; } N long long c3(struct S *s) { return (s->w << 20) + 0ll; }
N int c4(W v) { int x = v << 16; return x < 0; } N int c5(W v) { return (v + 0) << 16 < 0; } N int c6(W v) { return (v & 0xff00) << 16 < 0; } N long long c7(W v) { return (v | 1) << 16; } N long long c8(int v) { return v << 28; } N int c9(int v) { return v << 28 < 0; } N int d1(void) { int v = 8; int r = 0; for (int i = 0; i < 3; i++) r += v << 28 < i; return r; } N int d2(void) { W v = 84; W w = 25; return v << w < 11; } N int d3(int c) { return (c ? 'x' : 200) << 24 < 0; } N long long d4(W v) { v <<= 1; return v << 16; } N int d5(void) { int v = 8, k = 28; return (v << k) < 0; } N int d6(_Bool b) { return b << 31 < 0; } N long long d7(_Bool b) { return b << 31; } N long long d8(void) { return (long long)((B)200 << 24); }
int main(void) { W p[2] = { 1, 0xffff }; struct S s = { 200, 0xfff, 1 };
 printf("%d%d%d%d%d%d %lld %lld %lld\n", a1(), a2(), a3(84), a4(84), a5(200), a6(200), a7(0x8000), a8(), a9()); printf("%d%d %g %d %d %d %lld %d %d\n", b1(0x8000, 16), b2(0x8000, 16), b3(200), b4(0xffff), b5(0xffff), b6(0xfff0), b7(0xffff, 3), b8(0x8000), b9(p, 1));
 printf("%d%d %lld %d%d%d %lld %lld %d %d %d %d %lld %d %d %lld %lld\n", c1(&s), c2(&s), c3(&s), c4(0x8000), c5(0x8000), c6(0x8000), c7(0x8000), c8(8), c9(8), d1(), d2(), d3(0), d4(0xc000), d5(), d6(1), d7(1), d8()); return 0; }
