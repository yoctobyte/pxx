/* a 128-bit value returned, passed and assigned as another type and back */
#include <stdio.h>
#include <stdbool.h>
typedef unsigned __int128 u128; typedef __int128 i128; typedef unsigned long long U;
static U mulh(U a, U b) { return (u128)a * b >> 64; }
static int neg(i128 a) { return -a; }
static bool nz(u128 a) { return a; }
static double dbl(i128 a) { return a; }
static float flt(u128 a) { return a; }
static u128 wide(U a) { return a; }
static i128 swide(int a) { return a; }
static i128 fromd(double a) { return a; }
static unsigned char uc(u128 a) { return a >> 3; }
static u128 pick(int c, U a) { return c ? a : (u128)1 << 70; }
static void take(U a, int b, double d, bool e) { printf("%llu %d %g %d\n", a, b, d, e); }
static void takew(u128 a, i128 b) { printf("%llx %llx %llx %llx\n", (U)(a >> 64), (U)a, (U)(b >> 64), (U)b); }
static u128 id(u128 u) { return u; }
static U low(U u) { return u; }
struct S { U u; short s; double d; bool b; u128 w; };
int main(void) {
  u128 x = ((u128)5 << 64) + 0x1234; i128 y = -7; volatile int one = 1;
  printf("%llx %d %d %d %g %g %d\n", mulh(~0ull, 0x123456789abcdefull), neg(y), nz(x), nz((u128)1 << 100), dbl(y), flt((u128)1 << 80), uc(x));
  takew(wide(~0ull), swide(-3)); takew(fromd(-2.5), pick(0, 1)); takew(pick(1, 9), y);
  take(x, y, y, x); takew(7u, -7);
  struct S s = { x, y, y, (u128)1 << 90, -1 }; printf("%llx %d %g %d %llx\n", s.u, s.s, s.d, s.b, (U)(s.w >> 64));
  s.u = y; s.s = x; s.d = x; s.b = x - x; s.w = one; printf("%llx %d %g %d %llx\n", s.u, s.s, s.d, s.b, (U)s.w);
  U a[3] = { x, y, x >> 60 }; a[one] += x; int i = 3; i += y; i *= (i128)3; printf("%llx %llx %llx %d\n", a[0], a[1], a[2], i);
  switch ((int)y) { case -7: puts("m7"); } if (x) puts("t"); if (!y) puts("no"); while (x > 1) x >>= 9; printf("%llu %d %d\n", (U)x, y < 0 && x, (x ? 3 : 4));
  int arr[4] = { 1, 2, 3, 4 }; u128 ix = 2; printf("%d %d %d\n", arr[ix], *(arr + ix), (int)(ix++ * 2)); double d = 1.5; d += ix; d = d * ix; printf("%g %d %d\n", d, d > ix, (int)(y / 2));
  u128 (*w)(u128) = id; U (*fl)(U) = low; bool (*fb)(u128) = nz; x = ((u128)5 << 64) + 0x1234; printf("%llx %llx %llx %d\n", low(x), fl(x), (U)(w(-1) >> 64), fb(x));
  return 0;
}
