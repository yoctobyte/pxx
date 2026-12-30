/* `(byte << 24) < 0` was never true on x86-64 and aarch64: the shifted value
   was read back as unsigned, like the byte.
   bug-c-a-shifted-byte-compares-as-unsigned-on-64-bit-targets */
#include <stdio.h>
typedef unsigned char u8; typedef long long L; typedef unsigned long long U;
#define N __attribute__((noinline)) static
N int a1(int x) { return (x << 24) < 0; }
N int a2(u8 x) { return (x << 24) < 0; }
N int a3(u8 x) { return 11 <= x << 31; }
N int a4(int x, int n) { return (x << n) == 0; }
N int a5(int x, int n) { return (x << n) > x; }
N int a6(int x) { if (x << 31) return 1; return 0; }
N int a7(int x) { return !(x << 4); }
N int a8(int x) { return (x << 4) && 1; }
N int a9(int x, int n) { return (x << n) >> n; }
N int b1(int x) { return (x << 24) >> 24; }
N int b2(int x) { return (x << 24) / 3; }
N int b3(int x) { while (x << 28) { x--; if (x < 5) return x; } return 99; }
N int b4(int x, int n) { switch (x << n) { case 0: return 1; case -2147483647 - 1: return 2; } return 3; }
N L b5(int x, int n) { return x << n; }
N double b6(int x, int n) { return x << n; }
N int b7(int *p, int n) { return (*p << n) < 0 ? -1 : 1; }
N int b8(unsigned x, int n) { return (x << n) == 0; }
N int b9(unsigned x) { return (x << 24) > 5u; }
N int c1(int x, int n) { return (L)(x << n) < 0; }
N int c2(int x) { return (x << 24 | 1) < 0; }
N int c3(int x) { return ((x << 24) & (x << 25)) < 0; }
N int c4(int x) { return -(x << 24) > 0; }
N int c5(int x) { return ~(x << 24) >= 0; }
N int c6(int x, int y) { return (x << 24) < (y << 24); }
N int c7(const u8 *p) { return (p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]) < 0; }
N int d1(short a, U b) { return a >= b >> 1; }
N int d2(signed char a, U b) { return a > (b & 7); }
N int d3(int a, U b) { return (b >> 40) < a; }
N int d4(short a, U b) { return a == b >> 1; }
N int d5(int a, unsigned b) { return a >= (U)b; }
N int d6(short a, U b) { return a < b / 3; }
N int d7(short a, U b) { return a < b % 10; }
N int d8(short a, L b) { return a >= (b & 255); }
N int d9(short a, U b) { return (a & 7) < (b >> 1); }
N int e1(int a, U b) { if (a >= b >> 33) return 1; return 0; }
N int e2(U a, short b) { return (a >> 3) - b > 9; }
N int e3(int a, unsigned short b) { return a < (U)b; }
int main(void) { int i; int q = 0x81; u8 z[4] = {0x80, 1, 2, 3};
 printf("%d%d%d%d%d%d%d%d %d %d %d %d %d\n", a1(0x181), a2(200), a3(9), a4(256, 24), a5(0x181, 24), a6(2), a7(1 << 28), a8(1 << 28), a9(0x181, 24), b1(0x181), b2(0x181), b3(16), b4(1, 31));
 printf("%lld %g %d %d%d %d%d%d%d%d%d%d\n", b5(3, 31), b6(3, 31), b7(&q, 24), b8(256, 24), b9(256), c1(3, 31), c2(0x181), c3(0x1c0), c4(0x81), c5(0x81), c6(0x81, 1), c7(z));
 for (i = -300; i < 300; i += 227) printf("%d%d%d%d%d%d%d%d%d%d%d%d ", d1(i, 38), d2(i, 38), d3(i, 38), d4(i, 38), d5(i, 38), d6(i, 38), d7(i, 38), d8(i, 38), d9(i, 38), e1(i, 38), e2(38, i), e3(i, 38)); puts(""); return 0; }
