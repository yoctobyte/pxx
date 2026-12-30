/* every assignment operator x target type x source type x kind of target;
   the second column counts the evaluations of the target's index
   compared with gcc */
#include <stdio.h>
#include <string.h>
static int one = 1; static int calls; static int idx(int i) { calls++; return i; }
#define P(k, t, x) printf("%d %d %.10g\n", k, calls, (double)(x)); calls = 0;
static void c0(void) {
  unsigned long s = (unsigned long)-70000; one = 1;
  struct { char c; float f; char e; } x = {1, (float)0x123456789ll, 2};
  { double r = (double)(x.f = s); P(0, 0, r) }
  P(0, 0, x.f)
  P(0, 0, x.c + x.e)
  P(0, 0, (x.f) + 1)
  P(0, 0, sizeof(x.f))
}
static void c1(void) {
  float s = (float)1; one = 1;
  long x = (long)20;
  { double r = (double)(x = s * 1); P(1, 0, r) }
  P(1, 0, x)
  P(1, 0, (x) + 1)
  P(1, 0, sizeof(x))
}
static void c2(void) {
  double s = (double)1; one = 1;
  struct { short c; struct { char h; signed char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (signed char)20;
  { unsigned char r = (unsigned char)(x->n[idx(1)].f[one] += s); P(2, 0, r) }
  P(2, 0, y.n[1].f[1])
}
static void c3(void) {
  unsigned long s = (unsigned long)2147483647; one = 1;
  char y = (char)0, *x = &y;
  { unsigned r = (unsigned)(*x = s + one); P(3, 0, r) }
  P(3, 0, *x)
}
static void c4(void) {
  _Bool s = (_Bool)-0x123456789ll; one = 1;
  unsigned char y = (unsigned char)2147483647, *z = &y, **x = &z;
  { int r = (int)((**x)++); P(4, 0, r) }
  P(4, 0, **x)
  P(4, 0, (**x) + 1)
  P(4, 0, sizeof(**x))
}
static void c5(void) {
  double s = (double)2; one = 1;
  unsigned long y[4] = {(unsigned long)20, (unsigned long)20, (unsigned long)20, 1}, *x = y;
  { unsigned r = (unsigned)(*x++ = s); P(5, 0, r) }
  P(5, 0, y[0])
  P(5, 0, x - y)
  P(5, 0, y[1])
  P(5, 0, (y[0]) + 1)
  P(5, 0, sizeof(y[0]))
}
static void c6(void) {
  _Bool s = (_Bool)123456789; one = 1;
  static _Bool x; x = (_Bool)-1;
  { float r = (float)(x = s + one); P(6, 0, r) }
  P(6, 0, x)
}
static void c7(void) {
  signed char s = (signed char)100; one = 1;
  _Bool y = (_Bool)-70000, *x = &y;
  { double r = (double)(*x = s + one); P(7, 0, r) }
  P(7, 0, *x)
}
static void c8(void) {
  long long s = (long long)3; one = 1;
  static long long x; x = (long long)70000;
  { unsigned r = (unsigned)(x /= s); P(8, 0, r) }
  P(8, 0, x)
}
static void c9(void) {
  signed char s = (signed char)100; one = 1;
  struct { char c; float f; char e; } x = {1, (float)70000, 2};
  { double r = (double)(x.f /= s); P(9, 0, r) }
  P(9, 0, x.f)
  P(9, 0, x.c + x.e)
}
static void c10(void) {
  signed char s = (signed char)100; one = 1;
  struct { char c; double f; char e; } x = {1, (double)100, 2};
  { double r = (double)(x.f -= s * 1); P(10, 0, r) }
  P(10, 0, x.f)
  P(10, 0, x.c + x.e)
}
static void c11(void) {
  double s = (double)3; one = 1;
  unsigned char x = (unsigned char)1;
  { long long r = (long long)(++x); P(11, 0, r) }
  P(11, 0, x)
}
static void c12(void) {
  short s = (short)-129; one = 1;
  struct { short c; struct { char h; float f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (float)200;
  { double r = (double)((x->n[idx(1)].f[one])--); P(12, 0, r) }
  P(12, 0, y.n[1].f[1])
}
static void c13(void) {
  unsigned s = (unsigned)200; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)-100, 1};
  { float r = (float)(x.f = s + one); P(13, 0, r) }
  P(13, 0, x.f)
  P(13, 0, x.p + x.q * 10)
}
static void c14(void) {
  short s = (short)7; one = 1;
  unsigned short x = (unsigned short)100;
  { unsigned r = (unsigned)(x %= s); P(14, 0, r) }
  P(14, 0, x)
}
static void c15(void) {
  signed char s = (signed char)2147483647; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)30000, 1};
  { long long r = (long long)(x.f -= s + one); P(15, 0, r) }
  P(15, 0, x.f)
  P(15, 0, x.p + x.q * 10)
}
static void c16(void) {
  int s = (int)200; one = 1;
  unsigned char y[3] = {(unsigned char)2147483647, (unsigned char)2147483647, (unsigned char)2147483647}, *x = y;
  { double r = (double)(++x[idx(one)]); P(16, 0, r) }
  P(16, 0, x[1])
}
static void c17(void) {
  double s = (double)2; one = 1;
  unsigned long long y[3] = {(unsigned long long)1, (unsigned long long)1, (unsigned long long)1}, *x = y;
  { double r = (double)((x[idx(one)])++); P(17, 0, r) }
  P(17, 0, x[1])
  P(17, 0, (x[1]) + 1)
  P(17, 0, sizeof(x[1]))
}
static void c18(void) {
  unsigned long s = (unsigned long)0; one = 1;
  long x[3] = {(long)-70000, (long)-70000, (long)-70000};
  { int r = (int)(x[idx(1)] >>= s); P(18, 0, r) }
  P(18, 0, x[1])
}
static void c19(void) {
  unsigned short s = (unsigned short)7; one = 1;
  static int x; x = (int)7;
  { int r = (int)(x %= s); P(19, 0, r) }
  P(19, 0, x)
}
static void c20(void) {
  double s = (double)1; one = 1;
  struct { short c; struct { char h; long long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (long long)90;
  { long long r = (long long)(x->n[idx(1)].f[one] -= s); P(20, 0, r) }
  P(20, 0, y.n[1].f[1])
  P(20, 0, (y.n[1].f[1]) + 1)
  P(20, 0, sizeof(y.n[1].f[1]))
}
static void c21(void) {
  unsigned s = (unsigned)200; one = 1;
  unsigned short y[4] = {(unsigned short)-0x123456789ll, (unsigned short)-0x123456789ll, (unsigned short)-0x123456789ll, 1}, *x = y;
  { int r = (int)(*x++ |= s * 1); P(21, 0, r) }
  P(21, 0, y[0])
  P(21, 0, x - y)
  P(21, 0, y[1])
  P(21, 0, (y[0]) + 1)
  P(21, 0, sizeof(y[0]))
}
static void c22(void) {
  _Bool s = (_Bool)3; one = 1;
  struct { int p : 3; int f : 5; unsigned q : 2; } x = {1, (int)7, 1};
  { unsigned char r = (unsigned char)(x.f &= s); P(22, 0, r) }
  P(22, 0, x.f)
  P(22, 0, x.p + x.q * 10)
  P(22, 0, ((int)x.f) + 1)
  P(22, 0, sizeof(x))
}
static void c23(void) {
  double s = (double)1; one = 1;
  short x[3] = {(short)20, (short)20, (short)20};
  { int r = (int)(x[idx(1)] += s); P(23, 0, r) }
  P(23, 0, x[1])
}
static void c24(void) {
  double s = (double)3; one = 1;
  long long y = (long long)1, *x = &y;
  { unsigned r = (unsigned)(++*x); P(24, 0, r) }
  P(24, 0, *x)
  P(24, 0, (*x) + 1)
  P(24, 0, sizeof(*x))
}
static void c25(void) {
  float s = (float)1; one = 1;
  signed char y[4] = {(signed char)90, (signed char)90, (signed char)90, 1}, *x = y;
  { long long r = (long long)(*x++ -= s + one); P(25, 0, r) }
  P(25, 0, y[0])
  P(25, 0, x - y)
  P(25, 0, y[1])
}
static void c26(void) {
  double s = (double)0x123456789ll; one = 1;
  double y = (double)200, *z = &y, **x = &z;
  { double r = (double)(--**x); P(26, 0, r) }
  P(26, 0, **x)
  P(26, 0, (**x) + 1)
  P(26, 0, sizeof(**x))
}
static void c27(void) {
  int s = (int)123456789; one = 1;
  signed char y[4] = {(signed char)30000, (signed char)30000, (signed char)30000, 1}, *x = y;
  { unsigned char r = (unsigned char)(*x++ ^= s * 1); P(27, 0, r) }
  P(27, 0, y[0])
  P(27, 0, x - y)
  P(27, 0, y[1])
  P(27, 0, (y[0]) + 1)
  P(27, 0, sizeof(y[0]))
}
static void c28(void) {
  float s = (float)1; one = 1;
  unsigned long long y = (unsigned long long)5, *x = &y;
  { float r = (float)(--*x); P(28, 0, r) }
  P(28, 0, *x)
  P(28, 0, (*x) + 1)
  P(28, 0, sizeof(*x))
}
static void c29(void) {
  int s = (int)-1; one = 1;
  double x[3] = {(double)123456789, (double)123456789, (double)123456789};
  { double r = (double)(x[idx(1)] += s * 1); P(29, 0, r) }
  P(29, 0, x[1])
}
static void c30(void) {
  float s = (float)3; one = 1;
  unsigned y[4] = {(unsigned)1, (unsigned)1, (unsigned)1, 1}, *x = y;
  { float r = (float)(--(*x++)); P(30, 0, r) }
  P(30, 0, y[0])
  P(30, 0, x - y)
  P(30, 0, y[1])
}
static void c31(void) {
  float s = (float)1; one = 1;
  struct { char c; unsigned short f; char e; } x = {1, (unsigned short)20, 2};
  { unsigned r = (unsigned)(++x.f); P(31, 0, r) }
  P(31, 0, x.f)
  P(31, 0, x.c + x.e)
  P(31, 0, (x.f) + 1)
  P(31, 0, sizeof(x.f))
}
static void c32(void) {
  unsigned s = (unsigned)7; one = 1;
  struct { short p : 3; short f : 9; unsigned q : 2; } x = {1, (short)0x123456789ll, 1};
  { double r = (double)(x.f = s * 1); P(32, 0, r) }
  P(32, 0, x.f)
  P(32, 0, x.p + x.q * 10)
}
static void c33(void) {
  short s = (short)3; one = 1;
  static short x; x = (short)-129;
  { long long r = (long long)(x += s + one); P(33, 0, r) }
  P(33, 0, x)
  P(33, 0, (x) + 1)
  P(33, 0, sizeof(x))
}
static void c34(void) {
  double s = (double)3; one = 1;
  signed char y[4] = {(signed char)5, (signed char)5, (signed char)5, 1}, *x = y;
  { long long r = (long long)(++(*x++)); P(34, 0, r) }
  P(34, 0, y[0])
  P(34, 0, x - y)
  P(34, 0, y[1])
  P(34, 0, (y[0]) + 1)
  P(34, 0, sizeof(y[0]))
}
static void c35(void) {
  unsigned char s = (unsigned char)100; one = 1;
  struct { short c; struct { char h; unsigned short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned short)123456789;
  { double r = (double)(x->n[idx(1)].f[one] /= s); P(35, 0, r) }
  P(35, 0, y.n[1].f[1])
}
static void c36(void) {
  float s = (float)2; one = 1;
  struct { short c; struct { char h; int f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (int)20;
  { float r = (float)(x->n[idx(1)].f[one] += s + one); P(36, 0, r) }
  P(36, 0, y.n[1].f[1])
  P(36, 0, (y.n[1].f[1]) + 1)
  P(36, 0, sizeof(y.n[1].f[1]))
}
static void c37(void) {
  long s = (long)0; one = 1;
  int y[3] = {(int)-1, (int)-1, (int)-1}, *x = y;
  { long long r = (long long)(x[idx(one)] >>= s); P(37, 0, r) }
  P(37, 0, x[1])
}
static void c38(void) {
  float s = (float)3; one = 1;
  struct { char c; char f; char e; } x = {1, (char)1, 2};
  { unsigned char r = (unsigned char)((x.f)--); P(38, 0, r) }
  P(38, 0, x.f)
  P(38, 0, x.c + x.e)
}
static void c39(void) {
  double s = (double)3; one = 1;
  struct { short c; struct { char h; _Bool f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (_Bool)90;
  { long long r = (long long)(x->n[idx(1)].f[one] -= s * 1); P(39, 0, r) }
  P(39, 0, y.n[1].f[1])
}
static void c40(void) {
  _Bool s = (_Bool)0; one = 1;
  unsigned short y = (unsigned short)1, *x = &y;
  { float r = (float)(*x <<= s); P(40, 0, r) }
  P(40, 0, *x)
}
static void c41(void) {
  long s = (long)0x123456789ll; one = 1;
  struct { char c; short f; char e; } x = {1, (short)1, 2};
  { unsigned char r = (unsigned char)(x.f ^= s * 1); P(41, 0, r) }
  P(41, 0, x.f)
  P(41, 0, x.c + x.e)
}
static void c42(void) {
  unsigned char s = (unsigned char)200; one = 1;
  float y = (float)3, *x = &y;
  { double r = (double)(*x -= s + one); P(42, 0, r) }
  P(42, 0, *x)
}
static void c43(void) {
  double s = (double)2; one = 1;
  struct { char c; _Bool f; char e; } x = {1, (_Bool)1, 2};
  { unsigned char r = (unsigned char)((x.f)++); P(43, 0, r) }
  P(43, 0, x.f)
  P(43, 0, x.c + x.e)
  P(43, 0, (x.f) + 1)
  P(43, 0, sizeof(x.f))
}
static void c44(void) {
  unsigned long long s = (unsigned long long)3; one = 1;
  unsigned short y = (unsigned short)2147483647, *z = &y, **x = &z;
  { long long r = (long long)(**x += s * 1); P(44, 0, r) }
  P(44, 0, **x)
}
static void c45(void) {
  unsigned long long s = (unsigned long long)7; one = 1;
  unsigned short x = (unsigned short)0;
  { int r = (int)(x /= s + one); P(45, 0, r) }
  P(45, 0, x)
  P(45, 0, (x) + 1)
  P(45, 0, sizeof(x))
}
static void c46(void) {
  int s = (int)100; one = 1;
  struct { short c; struct { char h; int f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (int)123456789;
  { unsigned char r = (unsigned char)(x->n[idx(1)].f[one] |= s); P(46, 0, r) }
  P(46, 0, y.n[1].f[1])
}
static void c47(void) {
  float s = (float)3; one = 1;
  unsigned long long y = (unsigned long long)90, *x = &y;
  { float r = (float)(*x -= s); P(47, 0, r) }
  P(47, 0, *x)
  P(47, 0, (*x) + 1)
  P(47, 0, sizeof(*x))
}
static void c48(void) {
  float s = (float)2; one = 1;
  _Bool x[3] = {(_Bool)5, (_Bool)5, (_Bool)5};
  { float r = (float)(x[idx(1)] += s * 1); P(48, 0, r) }
  P(48, 0, x[1])
}
static void c49(void) {
  long long s = (long long)0x123456789ll; one = 1;
  struct { char c; double f; char e; } x = {1, (double)30000, 2};
  { double r = (double)(x.f -= s); P(49, 0, r) }
  P(49, 0, x.f)
  P(49, 0, x.c + x.e)
  P(49, 0, (x.f) + 1)
  P(49, 0, sizeof(x.f))
}
static void c50(void) {
  _Bool s = (_Bool)123456789; one = 1;
  double y = (double)-100, *z = &y, **x = &z;
  { double r = (double)(**x += s); P(50, 0, r) }
  P(50, 0, **x)
}
static void c51(void) {
  unsigned long long s = (unsigned long long)-100; one = 1;
  struct { short c; struct { char h; _Bool f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (_Bool)-0x123456789ll;
  { unsigned r = (unsigned)(x->n[idx(1)].f[one] |= s); P(51, 0, r) }
  P(51, 0, y.n[1].f[1])
}
static void c52(void) {
  unsigned long long s = (unsigned long long)0x123456789ll; one = 1;
  long y[4] = {(long)-1, (long)-1, (long)-1, 1}, *x = y;
  { unsigned r = (unsigned)((*x++)--); P(52, 0, r) }
  P(52, 0, y[0])
  P(52, 0, x - y)
  P(52, 0, y[1])
}
static void c53(void) {
  char s = (char)200; one = 1;
  signed char y[3] = {(signed char)-70000, (signed char)-70000, (signed char)-70000}, *x = y;
  { double r = (double)(--x[idx(one)]); P(53, 0, r) }
  P(53, 0, x[1])
}
static void c54(void) {
  double s = (double)2; one = 1;
  struct { short c; struct { char h; unsigned f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned)5;
  { long long r = (long long)((x->n[idx(1)].f[one])--); P(54, 0, r) }
  P(54, 0, y.n[1].f[1])
}
static void c55(void) {
  long s = (long)-1; one = 1;
  float x[3] = {(float)70000, (float)70000, (float)70000};
  { double r = (double)((x[idx(1)])--); P(55, 0, r) }
  P(55, 0, x[1])
  P(55, 0, (x[1]) + 1)
  P(55, 0, sizeof(x[1]))
}
static void c56(void) {
  long s = (long)-129; one = 1;
  struct { short c; struct { char h; short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (short)200;
  { float r = (float)((x->n[idx(1)].f[one])++); P(56, 0, r) }
  P(56, 0, y.n[1].f[1])
  P(56, 0, (y.n[1].f[1]) + 1)
  P(56, 0, sizeof(y.n[1].f[1]))
}
static void c57(void) {
  _Bool s = (_Bool)123456789; one = 1;
  int y = (int)70000, *z = &y, **x = &z;
  { int r = (int)(**x -= s + one); P(57, 0, r) }
  P(57, 0, **x)
}
static void c58(void) {
  unsigned long long s = (unsigned long long)-70000; one = 1;
  struct { char c; long long f; char e; } x = {1, (long long)-70000, 2};
  { unsigned char r = (unsigned char)(--x.f); P(58, 0, r) }
  P(58, 0, x.f)
  P(58, 0, x.c + x.e)
}
static void c59(void) {
  int s = (int)0; one = 1;
  unsigned y[4] = {(unsigned)127, (unsigned)127, (unsigned)127, 1}, *x = y;
  { unsigned char r = (unsigned char)(*x++ ^= s * 1); P(59, 0, r) }
  P(59, 0, y[0])
  P(59, 0, x - y)
  P(59, 0, y[1])
}
static void c60(void) {
  char s = (char)100; one = 1;
  int y[3] = {(int)123456789, (int)123456789, (int)123456789}, *x = y;
  { long long r = (long long)(x[idx(one)] /= s + one); P(60, 0, r) }
  P(60, 0, x[1])
}
static void c61(void) {
  float s = (float)3; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)20, 1};
  { double r = (double)(x.f = s); P(61, 0, r) }
  P(61, 0, x.f)
  P(61, 0, x.p + x.q * 10)
  P(61, 0, ((int)x.f) + 1)
  P(61, 0, sizeof(x))
}
static void c62(void) {
  float s = (float)3; one = 1;
  unsigned char x = (unsigned char)5;
  { int r = (int)(x += s); P(62, 0, r) }
  P(62, 0, x)
}
static void c63(void) {
  unsigned char s = (unsigned char)3; one = 1;
  struct { char c; unsigned long long f; char e; } x = {1, (unsigned long long)-70000, 2};
  { unsigned char r = (unsigned char)(x.f >>= s); P(63, 0, r) }
  P(63, 0, x.f)
  P(63, 0, x.c + x.e)
}
static void c64(void) {
  double s = (double)2; one = 1;
  unsigned short y = (unsigned short)20, *z = &y, **x = &z;
  { int r = (int)((**x)--); P(64, 0, r) }
  P(64, 0, **x)
}
static void c65(void) {
  float s = (float)0x123456789ll; one = 1;
  float x = (float)0;
  { double r = (double)(--x); P(65, 0, r) }
  P(65, 0, x)
}
static void c66(void) {
  double s = (double)1; one = 1;
  struct { short c; struct { char h; unsigned short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned short)5;
  { float r = (float)(x->n[idx(1)].f[one] += s); P(66, 0, r) }
  P(66, 0, y.n[1].f[1])
}
static void c67(void) {
  int s = (int)7; one = 1;
  double x = (double)1;
  { double r = (double)(x /= s); P(67, 0, r) }
  P(67, 0, x)
}
static void c68(void) {
  char s = (char)3; one = 1;
  unsigned short y[3] = {(unsigned short)5, (unsigned short)5, (unsigned short)5}, *x = y;
  { unsigned r = (unsigned)(x[idx(one)] <<= s); P(68, 0, r) }
  P(68, 0, x[1])
  P(68, 0, (x[1]) + 1)
  P(68, 0, sizeof(x[1]))
}
static void c69(void) {
  signed char s = (signed char)3; one = 1;
  char y[4] = {(char)100, (char)100, (char)100, 1}, *x = y;
  { int r = (int)(*x++ %= s); P(69, 0, r) }
  P(69, 0, y[0])
  P(69, 0, x - y)
  P(69, 0, y[1])
}
static void c70(void) {
  double s = (double)1; one = 1;
  struct { short c; struct { char h; _Bool f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (_Bool)20;
  { long long r = (long long)(x->n[idx(1)].f[one] += s * 1); P(70, 0, r) }
  P(70, 0, y.n[1].f[1])
}
static void c71(void) {
  float s = (float)-0x123456789ll; one = 1;
  float x = (float)-1;
  { double r = (double)((x)--); P(71, 0, r) }
  P(71, 0, x)
}
static void c72(void) {
  signed char s = (signed char)0; one = 1;
  struct { unsigned p : 3; unsigned f : 7; unsigned q : 2; } x = {1, (unsigned)5, 1};
  { int r = (int)(x.f <<= s); P(72, 0, r) }
  P(72, 0, x.f)
  P(72, 0, x.p + x.q * 10)
}
static void c73(void) {
  float s = (float)7; one = 1;
  float y = (float)30000, *x = &y;
  { double r = (double)(++*x); P(73, 0, r) }
  P(73, 0, *x)
}
static void c74(void) {
  double s = (double)3; one = 1;
  struct { char c; int f; char e; } x = {1, (int)5, 2};
  { unsigned char r = (unsigned char)(--x.f); P(74, 0, r) }
  P(74, 0, x.f)
  P(74, 0, x.c + x.e)
}
static void c75(void) {
  double s = (double)3; one = 1;
  struct { int p : 3; int f : 17; unsigned q : 2; } x = {1, (int)5, 1};
  { int r = (int)(x.f /= s + one); P(75, 0, r) }
  P(75, 0, x.f)
  P(75, 0, x.p + x.q * 10)
}
static void c76(void) {
  unsigned long long s = (unsigned long long)-129; one = 1;
  long x[3] = {(long)1, (long)1, (long)1};
  { unsigned char r = (unsigned char)(x[idx(1)] &= s); P(76, 0, r) }
  P(76, 0, x[1])
  P(76, 0, (x[1]) + 1)
  P(76, 0, sizeof(x[1]))
}
static void c77(void) {
  long long s = (long long)-0x123456789ll; one = 1;
  unsigned y = (unsigned)0, *z = &y, **x = &z;
  { int r = (int)(**x = s + one); P(77, 0, r) }
  P(77, 0, **x)
}
static void c78(void) {
  unsigned long s = (unsigned long)123456789; one = 1;
  unsigned y = (unsigned)0x123456789ll, *x = &y;
  { double r = (double)(*x |= s); P(78, 0, r) }
  P(78, 0, *x)
}
static void c79(void) {
  unsigned long s = (unsigned long)127; one = 1;
  short y[4] = {(short)200, (short)200, (short)200, 1}, *x = y;
  { int r = (int)(*x++ &= s); P(79, 0, r) }
  P(79, 0, y[0])
  P(79, 0, x - y)
  P(79, 0, y[1])
}
static void c80(void) {
  unsigned long s = (unsigned long)-0x123456789ll; one = 1;
  unsigned y[4] = {(unsigned)30000, (unsigned)30000, (unsigned)30000, 1}, *x = y;
  { double r = (double)(--(*x++)); P(80, 0, r) }
  P(80, 0, y[0])
  P(80, 0, x - y)
  P(80, 0, y[1])
  P(80, 0, (y[0]) + 1)
  P(80, 0, sizeof(y[0]))
}
static void c81(void) {
  unsigned char s = (unsigned char)1; one = 1;
  unsigned long long y[3] = {(unsigned long long)2147483647, (unsigned long long)2147483647, (unsigned long long)2147483647}, *x = y;
  { unsigned r = (unsigned)(x[idx(one)] = s * 1); P(81, 0, r) }
  P(81, 0, x[1])
  P(81, 0, (x[1]) + 1)
  P(81, 0, sizeof(x[1]))
}
static void c82(void) {
  char s = (char)-100; one = 1;
  char x[3] = {(char)-1, (char)-1, (char)-1};
  { float r = (float)(--x[idx(1)]); P(82, 0, r) }
  P(82, 0, x[1])
}
static void c83(void) {
  double s = (double)-100; one = 1;
  double y = (double)127, *x = &y;
  { double r = (double)(*x += s); P(83, 0, r) }
  P(83, 0, *x)
}
static void c84(void) {
  float s = (float)1; one = 1;
  struct { short p : 3; short f : 9; unsigned q : 2; } x = {1, (short)1, 1};
  { unsigned char r = (unsigned char)((x.f)++); P(84, 0, r) }
  P(84, 0, x.f)
  P(84, 0, x.p + x.q * 10)
}
static void c85(void) {
  long long s = (long long)1; one = 1;
  long y[4] = {(long)2147483647, (long)2147483647, (long)2147483647, 1}, *x = y;
  { double r = (double)(*x++ |= s); P(85, 0, r) }
  P(85, 0, y[0])
  P(85, 0, x - y)
  P(85, 0, y[1])
  P(85, 0, (y[0]) + 1)
  P(85, 0, sizeof(y[0]))
}
static void c86(void) {
  long long s = (long long)-0x123456789ll; one = 1;
  _Bool x[3] = {(_Bool)-129, (_Bool)-129, (_Bool)-129};
  { float r = (float)(x[idx(1)] &= s); P(86, 0, r) }
  P(86, 0, x[1])
}
static void c87(void) {
  long long s = (long long)2; one = 1;
  int y = (int)3, *z = &y, **x = &z;
  { float r = (float)(**x <<= s); P(87, 0, r) }
  P(87, 0, **x)
}
static void c88(void) {
  signed char s = (signed char)70000; one = 1;
  struct { char c; float f; char e; } x = {1, (float)1, 2};
  { double r = (double)((x.f)++); P(88, 0, r) }
  P(88, 0, x.f)
  P(88, 0, x.c + x.e)
  P(88, 0, (x.f) + 1)
  P(88, 0, sizeof(x.f))
}
static void c89(void) {
  unsigned char s = (unsigned char)100; one = 1;
  char x[3] = {(char)0, (char)0, (char)0};
  { int r = (int)(x[idx(1)] /= s * 1); P(89, 0, r) }
  P(89, 0, x[1])
}
static void c90(void) {
  float s = (float)1; one = 1;
  unsigned x[3] = {(unsigned)1, (unsigned)1, (unsigned)1};
  { int r = (int)(x[idx(1)] *= s * 1); P(90, 0, r) }
  P(90, 0, x[1])
}
static void c91(void) {
  double s = (double)2; one = 1;
  int y = (int)20, *x = &y;
  { unsigned char r = (unsigned char)((*x)++); P(91, 0, r) }
  P(91, 0, *x)
}
static void c92(void) {
  unsigned long s = (unsigned long)-3; one = 1;
  struct { int p : 3; int f : 17; unsigned q : 2; } x = {1, (int)3, 1};
  { unsigned r = (unsigned)(x.f *= s + one); P(92, 0, r) }
  P(92, 0, x.f)
  P(92, 0, x.p + x.q * 10)
  P(92, 0, ((int)x.f) + 1)
  P(92, 0, sizeof(x))
}
static void c93(void) {
  unsigned char s = (unsigned char)11; one = 1;
  struct { int p : 3; int f : 5; unsigned q : 2; } x = {1, (int)100, 1};
  { float r = (float)(x.f *= s + one); P(93, 0, r) }
  P(93, 0, x.f)
  P(93, 0, x.p + x.q * 10)
}
static void c94(void) {
  char s = (char)200; one = 1;
  struct { char c; float f; char e; } x = {1, (float)3, 2};
  { double r = (double)(++x.f); P(94, 0, r) }
  P(94, 0, x.f)
  P(94, 0, x.c + x.e)
}
static void c95(void) {
  char s = (char)-70000; one = 1;
  struct { short c; struct { char h; signed char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (signed char)-1;
  { int r = (int)(x->n[idx(1)].f[one] = s); P(95, 0, r) }
  P(95, 0, y.n[1].f[1])
}
static void c96(void) {
  double s = (double)3; one = 1;
  struct { unsigned p : 3; unsigned f : 31; unsigned q : 2; } x = {1, (unsigned)20, 1};
  { long long r = (long long)((x.f)++); P(96, 0, r) }
  P(96, 0, x.f)
  P(96, 0, x.p + x.q * 10)
}
static void c97(void) {
  unsigned long s = (unsigned long)0; one = 1;
  struct { short c; struct { char h; long long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (long long)-100;
  { double r = (double)(x->n[idx(1)].f[one] >>= s); P(97, 0, r) }
  P(97, 0, y.n[1].f[1])
}
static void c98(void) {
  double s = (double)3; one = 1;
  unsigned x = (unsigned)90;
  { int r = (int)(x -= s * 1); P(98, 0, r) }
  P(98, 0, x)
}
static void c99(void) {
  long s = (long)-0x123456789ll; one = 1;
  short y = (short)1, *z = &y, **x = &z;
  { unsigned char r = (unsigned char)(++**x); P(99, 0, r) }
  P(99, 0, **x)
  P(99, 0, (**x) + 1)
  P(99, 0, sizeof(**x))
}
static void c100(void) {
  unsigned short s = (unsigned short)0x123456789ll; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)70000, 1};
  { long long r = (long long)((x.f)--); P(100, 0, r) }
  P(100, 0, x.f)
  P(100, 0, x.p + x.q * 10)
}
static void c101(void) {
  signed char s = (signed char)-3; one = 1;
  double y = (double)7, *z = &y, **x = &z;
  { double r = (double)(**x *= s * 1); P(101, 0, r) }
  P(101, 0, **x)
}
static void c102(void) {
  double s = (double)3; one = 1;
  struct { char c; short f; char e; } x = {1, (short)1, 2};
  { long long r = (long long)(x.f += s); P(102, 0, r) }
  P(102, 0, x.f)
  P(102, 0, x.c + x.e)
}
static void c103(void) {
  double s = (double)1; one = 1;
  static char x; x = (char)20;
  { double r = (double)(++x); P(103, 0, r) }
  P(103, 0, x)
}
static void c104(void) {
  double s = (double)2; one = 1;
  char y = (char)1, *x = &y;
  { long long r = (long long)(*x += s * 1); P(104, 0, r) }
  P(104, 0, *x)
  P(104, 0, (*x) + 1)
  P(104, 0, sizeof(*x))
}
static void c105(void) {
  signed char s = (signed char)-1; one = 1;
  static short x; x = (short)-1;
  { int r = (int)(x = s * 1); P(105, 0, r) }
  P(105, 0, x)
  P(105, 0, (x) + 1)
  P(105, 0, sizeof(x))
}
static void c106(void) {
  short s = (short)127; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)70000, 1};
  { double r = (double)(x.f = s * 1); P(106, 0, r) }
  P(106, 0, x.f)
  P(106, 0, x.p + x.q * 10)
}
static void c107(void) {
  float s = (float)3; one = 1;
  struct { short c; struct { char h; unsigned char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned char)1;
  { float r = (float)((x->n[idx(1)].f[one])++); P(107, 0, r) }
  P(107, 0, y.n[1].f[1])
}
static void c108(void) {
  long s = (long)-129; one = 1;
  unsigned long long y = (unsigned long long)127, *x = &y;
  { double r = (double)(++*x); P(108, 0, r) }
  P(108, 0, *x)
}
static void c109(void) {
  long s = (long)-5; one = 1;
  float y = (float)0, *x = &y;
  { double r = (double)(*x /= s * 1); P(109, 0, r) }
  P(109, 0, *x)
  P(109, 0, (*x) + 1)
  P(109, 0, sizeof(*x))
}
static void c110(void) {
  char s = (char)-0x123456789ll; one = 1;
  _Bool y = (_Bool)70000, *z = &y, **x = &z;
  { unsigned char r = (unsigned char)(**x += s * 1); P(110, 0, r) }
  P(110, 0, **x)
}
static void c111(void) {
  double s = (double)30000; one = 1;
  struct { char c; float f; char e; } x = {1, (float)0x123456789ll, 2};
  { double r = (double)(--x.f); P(111, 0, r) }
  P(111, 0, x.f)
  P(111, 0, x.c + x.e)
  P(111, 0, (x.f) + 1)
  P(111, 0, sizeof(x.f))
}
static void c112(void) {
  double s = (double)3; one = 1;
  long x[3] = {(long)20, (long)20, (long)20};
  { unsigned r = (unsigned)(++x[idx(1)]); P(112, 0, r) }
  P(112, 0, x[1])
}
static void c113(void) {
  float s = (float)123456789; one = 1;
  struct { char c; float f; char e; } x = {1, (float)3, 2};
  { double r = (double)(x.f += s); P(113, 0, r) }
  P(113, 0, x.f)
  P(113, 0, x.c + x.e)
}
static void c114(void) {
  unsigned long long s = (unsigned long long)0; one = 1;
  struct { int p : 3; int f : 5; unsigned q : 2; } x = {1, (int)1, 1};
  { double r = (double)(x.f >>= s); P(114, 0, r) }
  P(114, 0, x.f)
  P(114, 0, x.p + x.q * 10)
}
static void c115(void) {
  unsigned s = (unsigned)1; one = 1;
  long long y = (long long)200, *z = &y, **x = &z;
  { float r = (float)(**x >>= s); P(115, 0, r) }
  P(115, 0, **x)
  P(115, 0, (**x) + 1)
  P(115, 0, sizeof(**x))
}
static void c116(void) {
  float s = (float)3; one = 1;
  unsigned x = (unsigned)5;
  { unsigned r = (unsigned)(--x); P(116, 0, r) }
  P(116, 0, x)
}
static void c117(void) {
  long s = (long)-129; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)70000, 1};
  { unsigned r = (unsigned)(x.f &= s); P(117, 0, r) }
  P(117, 0, x.f)
  P(117, 0, x.p + x.q * 10)
  P(117, 0, ((int)x.f) + 1)
  P(117, 0, sizeof(x))
}
static void c118(void) {
  char s = (char)2; one = 1;
  short x[3] = {(short)-0x123456789ll, (short)-0x123456789ll, (short)-0x123456789ll};
  { unsigned r = (unsigned)(x[idx(1)] >>= s); P(118, 0, r) }
  P(118, 0, x[1])
  P(118, 0, (x[1]) + 1)
  P(118, 0, sizeof(x[1]))
}
static void c119(void) {
  double s = (double)1; one = 1;
  struct { short c; struct { char h; unsigned long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned long)1;
  { int r = (int)(x->n[idx(1)].f[one] = s * 1); P(119, 0, r) }
  P(119, 0, y.n[1].f[1])
}
static void c120(void) {
  unsigned s = (unsigned)3; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)1, 1};
  { int r = (int)(x.f <<= s); P(120, 0, r) }
  P(120, 0, x.f)
  P(120, 0, x.p + x.q * 10)
}
static void c121(void) {
  float s = (float)100; one = 1;
  double x = (double)-1;
  { double r = (double)((x)--); P(121, 0, r) }
  P(121, 0, x)
}
static void c122(void) {
  float s = (float)2; one = 1;
  int y = (int)5, *z = &y, **x = &z;
  { float r = (float)(**x += s + one); P(122, 0, r) }
  P(122, 0, **x)
}
static void c123(void) {
  double s = (double)3; one = 1;
  long long y[3] = {(long long)1, (long long)1, (long long)1}, *x = y;
  { long long r = (long long)(x[idx(one)] = s + one); P(123, 0, r) }
  P(123, 0, x[1])
}
static void c124(void) {
  float s = (float)3; one = 1;
  float x = (float)-0x123456789ll;
  { double r = (double)(x /= s + one); P(124, 0, r) }
  P(124, 0, x)
}
static void c125(void) {
  long long s = (long long)7; one = 1;
  float x[3] = {(float)0x123456789ll, (float)0x123456789ll, (float)0x123456789ll};
  { double r = (double)(x[idx(1)] /= s); P(125, 0, r) }
  P(125, 0, x[1])
}
static void c126(void) {
  short s = (short)3; one = 1;
  int y[4] = {(int)3, (int)3, (int)3, 1}, *x = y;
  { unsigned r = (unsigned)(*x++ <<= s); P(126, 0, r) }
  P(126, 0, y[0])
  P(126, 0, x - y)
  P(126, 0, y[1])
}
static void c127(void) {
  int s = (int)7; one = 1;
  static unsigned short x; x = (unsigned short)7;
  { unsigned r = (unsigned)(x /= s); P(127, 0, r) }
  P(127, 0, x)
}
static void c128(void) {
  unsigned s = (unsigned)123456789; one = 1;
  struct { int p : 3; int f : 17; unsigned q : 2; } x = {1, (int)200, 1};
  { int r = (int)(x.f += s + one); P(128, 0, r) }
  P(128, 0, x.f)
  P(128, 0, x.p + x.q * 10)
  P(128, 0, ((int)x.f) + 1)
  P(128, 0, sizeof(x))
}
static void c129(void) {
  _Bool s = (_Bool)123456789; one = 1;
  struct { char c; float f; char e; } x = {1, (float)7, 2};
  { double r = (double)((x.f)++); P(129, 0, r) }
  P(129, 0, x.f)
  P(129, 0, x.c + x.e)
  P(129, 0, (x.f) + 1)
  P(129, 0, sizeof(x.f))
}
static void c130(void) {
  char s = (char)-70000; one = 1;
  unsigned char x = (unsigned char)0;
  { unsigned r = (unsigned)(x ^= s); P(130, 0, r) }
  P(130, 0, x)
  P(130, 0, (x) + 1)
  P(130, 0, sizeof(x))
}
static void c131(void) {
  unsigned char s = (unsigned char)7; one = 1;
  struct { char c; char f; char e; } x = {1, (char)-70000, 2};
  { unsigned r = (unsigned)(x.f += s + one); P(131, 0, r) }
  P(131, 0, x.f)
  P(131, 0, x.c + x.e)
}
static void c132(void) {
  float s = (float)2; one = 1;
  _Bool y = (_Bool)20, *x = &y;
  { float r = (float)(*x = s); P(132, 0, r) }
  P(132, 0, *x)
}
static void c133(void) {
  float s = (float)3; one = 1;
  unsigned long y[4] = {(unsigned long)5, (unsigned long)5, (unsigned long)5, 1}, *x = y;
  { double r = (double)((*x++)--); P(133, 0, r) }
  P(133, 0, y[0])
  P(133, 0, x - y)
  P(133, 0, y[1])
  P(133, 0, (y[0]) + 1)
  P(133, 0, sizeof(y[0]))
}
static void c134(void) {
  float s = (float)3; one = 1;
  short x[3] = {(short)20, (short)20, (short)20};
  { double r = (double)(x[idx(1)] = s); P(134, 0, r) }
  P(134, 0, x[1])
}
static void c135(void) {
  double s = (double)3; one = 1;
  struct { short c; struct { char h; unsigned short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned short)5;
  { unsigned r = (unsigned)(x->n[idx(1)].f[one] += s); P(135, 0, r) }
  P(135, 0, y.n[1].f[1])
  P(135, 0, (y.n[1].f[1]) + 1)
  P(135, 0, sizeof(y.n[1].f[1]))
}
static void c136(void) {
  unsigned long s = (unsigned long)200; one = 1;
  unsigned long long y = (unsigned long long)127, *z = &y, **x = &z;
  { unsigned r = (unsigned)(**x -= s + one); P(136, 0, r) }
  P(136, 0, **x)
}
static void c137(void) {
  double s = (double)1; one = 1;
  struct { short c; struct { char h; unsigned short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned short)5;
  { unsigned r = (unsigned)(++x->n[idx(1)].f[one]); P(137, 0, r) }
  P(137, 0, y.n[1].f[1])
}
static void c138(void) {
  signed char s = (signed char)-5; one = 1;
  struct { char c; float f; char e; } x = {1, (float)-100, 2};
  { double r = (double)(x.f /= s + one); P(138, 0, r) }
  P(138, 0, x.f)
  P(138, 0, x.c + x.e)
  P(138, 0, (x.f) + 1)
  P(138, 0, sizeof(x.f))
}
static void c139(void) {
  float s = (float)2; one = 1;
  long y[3] = {(long)20, (long)20, (long)20}, *x = y;
  { long long r = (long long)(x[idx(one)] /= s + one); P(139, 0, r) }
  P(139, 0, x[1])
}
static void c140(void) {
  signed char s = (signed char)100; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)1, 1};
  { unsigned char r = (unsigned char)(++x.f); P(140, 0, r) }
  P(140, 0, x.f)
  P(140, 0, x.p + x.q * 10)
  P(140, 0, ((int)x.f) + 1)
  P(140, 0, sizeof(x))
}
static void c141(void) {
  long s = (long)-5; one = 1;
  unsigned long long y = (unsigned long long)-129, *z = &y, **x = &z;
  { double r = (double)(**x /= s); P(141, 0, r) }
  P(141, 0, **x)
}
static void c142(void) {
  int s = (int)3; one = 1;
  unsigned long y[4] = {(unsigned long)30000, (unsigned long)30000, (unsigned long)30000, 1}, *x = y;
  { unsigned char r = (unsigned char)(*x++ /= s * 1); P(142, 0, r) }
  P(142, 0, y[0])
  P(142, 0, x - y)
  P(142, 0, y[1])
}
static void c143(void) {
  unsigned char s = (unsigned char)0; one = 1;
  signed char x = (signed char)-0x123456789ll;
  { int r = (int)(x = s * 1); P(143, 0, r) }
  P(143, 0, x)
}
static void c144(void) {
  unsigned long long s = (unsigned long long)2; one = 1;
  signed char x[3] = {(signed char)1, (signed char)1, (signed char)1};
  { long long r = (long long)(x[idx(1)] <<= s); P(144, 0, r) }
  P(144, 0, x[1])
}
static void c145(void) {
  float s = (float)2; one = 1;
  short y[4] = {(short)20, (short)20, (short)20, 1}, *x = y;
  { int r = (int)(--(*x++)); P(145, 0, r) }
  P(145, 0, y[0])
  P(145, 0, x - y)
  P(145, 0, y[1])
}
static void c146(void) {
  _Bool s = (_Bool)200; one = 1;
  unsigned long long x[3] = {(unsigned long long)127, (unsigned long long)127, (unsigned long long)127};
  { float r = (float)(x[idx(1)] ^= s * 1); P(146, 0, r) }
  P(146, 0, x[1])
}
static void c147(void) {
  double s = (double)7; one = 1;
  struct { char c; float f; char e; } x = {1, (float)-1, 2};
  { double r = (double)(++x.f); P(147, 0, r) }
  P(147, 0, x.f)
  P(147, 0, x.c + x.e)
}
static void c148(void) {
  _Bool s = (_Bool)-0x123456789ll; one = 1;
  struct { unsigned p : 3; unsigned f : 31; unsigned q : 2; } x = {1, (unsigned)1, 1};
  { float r = (float)(x.f += s); P(148, 0, r) }
  P(148, 0, x.f)
  P(148, 0, x.p + x.q * 10)
}
static void c149(void) {
  unsigned long s = (unsigned long)0; one = 1;
  static long long x; x = (long long)1;
  { unsigned char r = (unsigned char)(x &= s); P(149, 0, r) }
  P(149, 0, x)
}
static void c150(void) {
  _Bool s = (_Bool)2147483647; one = 1;
  struct { short c; struct { char h; signed char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (signed char)-0x123456789ll;
  { long long r = (long long)(--x->n[idx(1)].f[one]); P(150, 0, r) }
  P(150, 0, y.n[1].f[1])
  P(150, 0, (y.n[1].f[1]) + 1)
  P(150, 0, sizeof(y.n[1].f[1]))
}
static void c151(void) {
  _Bool s = (_Bool)-100; one = 1;
  unsigned long long y = (unsigned long long)123456789, *x = &y;
  { unsigned char r = (unsigned char)(*x -= s * 1); P(151, 0, r) }
  P(151, 0, *x)
}
static void c152(void) {
  char s = (char)0x123456789ll; one = 1;
  _Bool x = (_Bool)0;
  { int r = (int)(x -= s + one); P(152, 0, r) }
  P(152, 0, x)
}
static void c153(void) {
  unsigned char s = (unsigned char)7; one = 1;
  float y = (float)100, *z = &y, **x = &z;
  { double r = (double)(**x /= s + one); P(153, 0, r) }
  P(153, 0, **x)
  P(153, 0, (**x) + 1)
  P(153, 0, sizeof(**x))
}
static void c154(void) {
  char s = (char)100; one = 1;
  unsigned x[3] = {(unsigned)-100, (unsigned)-100, (unsigned)-100};
  { unsigned r = (unsigned)((x[idx(1)])++); P(154, 0, r) }
  P(154, 0, x[1])
}
static void c155(void) {
  unsigned long s = (unsigned long)0x123456789ll; one = 1;
  static unsigned long long x; x = (unsigned long long)0;
  { unsigned r = (unsigned)(x += s); P(155, 0, r) }
  P(155, 0, x)
}
static void c156(void) {
  double s = (double)3; one = 1;
  static long x; x = (long)20;
  { float r = (float)(x = s); P(156, 0, r) }
  P(156, 0, x)
}
static void c157(void) {
  double s = (double)3; one = 1;
  long long y[4] = {(long long)20, (long long)20, (long long)20, 1}, *x = y;
  { int r = (int)(++(*x++)); P(157, 0, r) }
  P(157, 0, y[0])
  P(157, 0, x - y)
  P(157, 0, y[1])
}
static void c158(void) {
  int s = (int)3; one = 1;
  unsigned long long y = (unsigned long long)5, *x = &y;
  { long long r = (long long)(*x <<= s); P(158, 0, r) }
  P(158, 0, *x)
}
static void c159(void) {
  float s = (float)1; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)90, 1};
  { int r = (int)(x.f -= s); P(159, 0, r) }
  P(159, 0, x.f)
  P(159, 0, x.p + x.q * 10)
}
static void c160(void) {
  float s = (float)3; one = 1;
  int x = (int)1;
  { unsigned r = (unsigned)(--x); P(160, 0, r) }
  P(160, 0, x)
  P(160, 0, (x) + 1)
  P(160, 0, sizeof(x))
}
static void c161(void) {
  double s = (double)2; one = 1;
  struct { char c; int f; char e; } x = {1, (int)5, 2};
  { unsigned char r = (unsigned char)(x.f /= s); P(161, 0, r) }
  P(161, 0, x.f)
  P(161, 0, x.c + x.e)
}
static void c162(void) {
  double s = (double)3; one = 1;
  struct { char c; unsigned char f; char e; } x = {1, (unsigned char)1, 2};
  { unsigned char r = (unsigned char)(x.f = s); P(162, 0, r) }
  P(162, 0, x.f)
  P(162, 0, x.c + x.e)
  P(162, 0, (x.f) + 1)
  P(162, 0, sizeof(x.f))
}
static void c163(void) {
  unsigned s = (unsigned)123456789; one = 1;
  double x = (double)-129;
  { double r = (double)((x)--); P(163, 0, r) }
  P(163, 0, x)
}
static void c164(void) {
  unsigned s = (unsigned)30000; one = 1;
  double y = (double)0x123456789ll, *z = &y, **x = &z;
  { double r = (double)(**x += s); P(164, 0, r) }
  P(164, 0, **x)
}
static void c165(void) {
  signed char s = (signed char)0x123456789ll; one = 1;
  char y = (char)-1, *x = &y;
  { float r = (float)(*x = s + one); P(165, 0, r) }
  P(165, 0, *x)
}
static void c166(void) {
  float s = (float)3; one = 1;
  struct { char c; int f; char e; } x = {1, (int)20, 2};
  { long long r = (long long)(x.f += s + one); P(166, 0, r) }
  P(166, 0, x.f)
  P(166, 0, x.c + x.e)
  P(166, 0, (x.f) + 1)
  P(166, 0, sizeof(x.f))
}
static void c167(void) {
  char s = (char)0; one = 1;
  float x = (float)2147483647;
  { double r = (double)(x -= s); P(167, 0, r) }
  P(167, 0, x)
  P(167, 0, (x) + 1)
  P(167, 0, sizeof(x))
}
static void c168(void) {
  long long s = (long long)-5; one = 1;
  struct { char c; signed char f; char e; } x = {1, (signed char)0x123456789ll, 2};
  { long long r = (long long)(x.f /= s * 1); P(168, 0, r) }
  P(168, 0, x.f)
  P(168, 0, x.c + x.e)
  P(168, 0, (x.f) + 1)
  P(168, 0, sizeof(x.f))
}
static void c169(void) {
  long long s = (long long)30000; one = 1;
  struct { unsigned p : 3; _Bool f : 1; unsigned q : 2; } x = {1, (_Bool)1, 1};
  { double r = (double)(x.f &= s); P(169, 0, r) }
  P(169, 0, x.f)
  P(169, 0, x.p + x.q * 10)
  P(169, 0, ((int)x.f) + 1)
  P(169, 0, sizeof(x))
}
static void c170(void) {
  unsigned short s = (unsigned short)-129; one = 1;
  struct { char c; float f; char e; } x = {1, (float)100, 2};
  { double r = (double)(x.f -= s); P(170, 0, r) }
  P(170, 0, x.f)
  P(170, 0, x.c + x.e)
}
static void c171(void) {
  signed char s = (signed char)1; one = 1;
  double y = (double)70000, *x = &y;
  { double r = (double)(*x += s); P(171, 0, r) }
  P(171, 0, *x)
  P(171, 0, (*x) + 1)
  P(171, 0, sizeof(*x))
}
static void c172(void) {
  unsigned short s = (unsigned short)-1; one = 1;
  short x = (short)3;
  { int r = (int)((x)--); P(172, 0, r) }
  P(172, 0, x)
}
static void c173(void) {
  _Bool s = (_Bool)30000; one = 1;
  unsigned short y = (unsigned short)-100, *x = &y;
  { unsigned char r = (unsigned char)(*x |= s * 1); P(173, 0, r) }
  P(173, 0, *x)
}
static void c174(void) {
  char s = (char)2147483647; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)-1, 1};
  { int r = (int)((x.f)--); P(174, 0, r) }
  P(174, 0, x.f)
  P(174, 0, x.p + x.q * 10)
}
static void c175(void) {
  int s = (int)2; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)5, 1};
  { int r = (int)(--x.f); P(175, 0, r) }
  P(175, 0, x.f)
  P(175, 0, x.p + x.q * 10)
}
static void c176(void) {
  unsigned s = (unsigned)100; one = 1;
  unsigned long y[3] = {(unsigned long)-129, (unsigned long)-129, (unsigned long)-129}, *x = y;
  { float r = (float)(x[idx(one)] += s + one); P(176, 0, r) }
  P(176, 0, x[1])
}
static void c177(void) {
  short s = (short)-1; one = 1;
  double y[3] = {(double)100, (double)100, (double)100}, *x = y;
  { double r = (double)(x[idx(one)] += s * 1); P(177, 0, r) }
  P(177, 0, x[1])
}
static void c178(void) {
  double s = (double)1; one = 1;
  int x[3] = {(int)5, (int)5, (int)5};
  { unsigned r = (unsigned)(x[idx(1)] /= s + one); P(178, 0, r) }
  P(178, 0, x[1])
}
static void c179(void) {
  signed char s = (signed char)70000; one = 1;
  struct { char c; unsigned long f; char e; } x = {1, (unsigned long)70000, 2};
  { int r = (int)(x.f |= s * 1); P(179, 0, r) }
  P(179, 0, x.f)
  P(179, 0, x.c + x.e)
}
static void c180(void) {
  int s = (int)1; one = 1;
  double y[4] = {(double)-100, (double)-100, (double)-100, 1}, *x = y;
  { double r = (double)(*x++ = s * 1); P(180, 0, r) }
  P(180, 0, y[0])
  P(180, 0, x - y)
  P(180, 0, y[1])
}
static void c181(void) {
  int s = (int)-100; one = 1;
  signed char y[4] = {(signed char)0, (signed char)0, (signed char)0, 1}, *x = y;
  { long long r = (long long)(*x++ = s + one); P(181, 0, r) }
  P(181, 0, y[0])
  P(181, 0, x - y)
  P(181, 0, y[1])
}
static void c182(void) {
  unsigned char s = (unsigned char)100; one = 1;
  short y = (short)-0x123456789ll, *x = &y;
  { float r = (float)(*x %= s); P(182, 0, r) }
  P(182, 0, *x)
}
static void c183(void) {
  float s = (float)-100; one = 1;
  double x[3] = {(double)200, (double)200, (double)200};
  { double r = (double)(x[idx(1)] = s + one); P(183, 0, r) }
  P(183, 0, x[1])
}
static void c184(void) {
  signed char s = (signed char)127; one = 1;
  static double x; x = (double)-1;
  { double r = (double)(x = s); P(184, 0, r) }
  P(184, 0, x)
}
static void c185(void) {
  _Bool s = (_Bool)-100; one = 1;
  struct { short c; struct { char h; double f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (double)0;
  { double r = (double)(--x->n[idx(1)].f[one]); P(185, 0, r) }
  P(185, 0, y.n[1].f[1])
}
static void c186(void) {
  unsigned s = (unsigned)-1; one = 1;
  unsigned y[3] = {(unsigned)0x123456789ll, (unsigned)0x123456789ll, (unsigned)0x123456789ll}, *x = y;
  { unsigned r = (unsigned)(x[idx(one)] &= s); P(186, 0, r) }
  P(186, 0, x[1])
}
static void c187(void) {
  float s = (float)1; one = 1;
  int y[4] = {(int)5, (int)5, (int)5, 1}, *x = y;
  { int r = (int)(--(*x++)); P(187, 0, r) }
  P(187, 0, y[0])
  P(187, 0, x - y)
  P(187, 0, y[1])
  P(187, 0, (y[0]) + 1)
  P(187, 0, sizeof(y[0]))
}
static void c188(void) {
  short s = (short)-5; one = 1;
  static unsigned x; x = (unsigned)127;
  { unsigned char r = (unsigned char)(x /= s * 1); P(188, 0, r) }
  P(188, 0, x)
}
static void c189(void) {
  signed char s = (signed char)2147483647; one = 1;
  float x[3] = {(float)2147483647, (float)2147483647, (float)2147483647};
  { double r = (double)(x[idx(1)] += s + one); P(189, 0, r) }
  P(189, 0, x[1])
}
static void c190(void) {
  int s = (int)100; one = 1;
  unsigned long long y[4] = {(unsigned long long)200, (unsigned long long)200, (unsigned long long)200, 1}, *x = y;
  { long long r = (long long)(*x++ &= s); P(190, 0, r) }
  P(190, 0, y[0])
  P(190, 0, x - y)
  P(190, 0, y[1])
}
static void c191(void) {
  _Bool s = (_Bool)123456789; one = 1;
  struct { char c; long long f; char e; } x = {1, (long long)-70000, 2};
  { unsigned char r = (unsigned char)(++x.f); P(191, 0, r) }
  P(191, 0, x.f)
  P(191, 0, x.c + x.e)
}
static void c192(void) {
  unsigned char s = (unsigned char)3; one = 1;
  _Bool x[3] = {(_Bool)1, (_Bool)1, (_Bool)1};
  { unsigned r = (unsigned)(x[idx(1)] >>= s); P(192, 0, r) }
  P(192, 0, x[1])
}
static void c193(void) {
  unsigned long s = (unsigned long)1; one = 1;
  struct { int p : 3; int f : 5; unsigned q : 2; } x = {1, (int)5, 1};
  { unsigned r = (unsigned)(x.f <<= s); P(193, 0, r) }
  P(193, 0, x.f)
  P(193, 0, x.p + x.q * 10)
}
static void c194(void) {
  char s = (char)2; one = 1;
  unsigned short y = (unsigned short)3, *z = &y, **x = &z;
  { long long r = (long long)(**x <<= s); P(194, 0, r) }
  P(194, 0, **x)
  P(194, 0, (**x) + 1)
  P(194, 0, sizeof(**x))
}
static void c195(void) {
  double s = (double)1; one = 1;
  signed char y[3] = {(signed char)20, (signed char)20, (signed char)20}, *x = y;
  { unsigned char r = (unsigned char)(x[idx(one)] += s); P(195, 0, r) }
  P(195, 0, x[1])
}
static void c196(void) {
  float s = (float)3; one = 1;
  static long x; x = (long)1;
  { long long r = (long long)(x *= s * 1); P(196, 0, r) }
  P(196, 0, x)
}
static void c197(void) {
  int s = (int)-0x123456789ll; one = 1;
  unsigned long y[3] = {(unsigned long)-0x123456789ll, (unsigned long)-0x123456789ll, (unsigned long)-0x123456789ll}, *x = y;
  { int r = (int)(x[idx(one)] += s + one); P(197, 0, r) }
  P(197, 0, x[1])
}
static void c198(void) {
  long s = (long)3; one = 1;
  struct { short c; struct { char h; unsigned f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned)100;
  { int r = (int)(x->n[idx(1)].f[one] <<= s); P(198, 0, r) }
  P(198, 0, y.n[1].f[1])
}
static void c199(void) {
  long s = (long)5; one = 1;
  float y[3] = {(float)100, (float)100, (float)100}, *x = y;
  { double r = (double)(x[idx(one)] *= s); P(199, 0, r) }
  P(199, 0, x[1])
  P(199, 0, (x[1]) + 1)
  P(199, 0, sizeof(x[1]))
}
static void c200(void) {
  int s = (int)200; one = 1;
  static unsigned long x; x = (unsigned long)100;
  { double r = (double)(--x); P(200, 0, r) }
  P(200, 0, x)
}
static void c201(void) {
  int s = (int)1; one = 1;
  struct { unsigned p : 3; _Bool f : 1; unsigned q : 2; } x = {1, (_Bool)20, 1};
  { unsigned r = (unsigned)(x.f = s); P(201, 0, r) }
  P(201, 0, x.f)
  P(201, 0, x.p + x.q * 10)
}
static void c202(void) {
  unsigned char s = (unsigned char)1; one = 1;
  unsigned long y[3] = {(unsigned long)-70000, (unsigned long)-70000, (unsigned long)-70000}, *x = y;
  { int r = (int)(x[idx(one)] >>= s); P(202, 0, r) }
  P(202, 0, x[1])
  P(202, 0, (x[1]) + 1)
  P(202, 0, sizeof(x[1]))
}
static void c203(void) {
  float s = (float)1; one = 1;
  struct { char c; unsigned long long f; char e; } x = {1, (unsigned long long)90, 2};
  { double r = (double)(x.f -= s); P(203, 0, r) }
  P(203, 0, x.f)
  P(203, 0, x.c + x.e)
}
static void c204(void) {
  int s = (int)3; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)0, 1};
  { unsigned r = (unsigned)(x.f >>= s); P(204, 0, r) }
  P(204, 0, x.f)
  P(204, 0, x.p + x.q * 10)
}
static void c205(void) {
  float s = (float)2; one = 1;
  long y = (long)1, *x = &y;
  { long long r = (long long)((*x)--); P(205, 0, r) }
  P(205, 0, *x)
}
static void c206(void) {
  int s = (int)2; one = 1;
  struct { unsigned p : 3; _Bool f : 1; unsigned q : 2; } x = {1, (_Bool)5, 1};
  { long long r = (long long)(x.f /= s + one); P(206, 0, r) }
  P(206, 0, x.f)
  P(206, 0, x.p + x.q * 10)
  P(206, 0, ((int)x.f) + 1)
  P(206, 0, sizeof(x))
}
static void c207(void) {
  float s = (float)2; one = 1;
  static unsigned long long x; x = (unsigned long long)1;
  { int r = (int)((x)++); P(207, 0, r) }
  P(207, 0, x)
}
static void c208(void) {
  float s = (float)2; one = 1;
  char y = (char)20, *x = &y;
  { unsigned r = (unsigned)((*x)++); P(208, 0, r) }
  P(208, 0, *x)
}
static void c209(void) {
  float s = (float)127; one = 1;
  double y[4] = {(double)127, (double)127, (double)127, 1}, *x = y;
  { double r = (double)(*x++ -= s * 1); P(209, 0, r) }
  P(209, 0, y[0])
  P(209, 0, x - y)
  P(209, 0, y[1])
  P(209, 0, (y[0]) + 1)
  P(209, 0, sizeof(y[0]))
}
static void c210(void) {
  float s = (float)1; one = 1;
  static unsigned char x; x = (unsigned char)20;
  { long long r = (long long)(x *= s * 1); P(210, 0, r) }
  P(210, 0, x)
}
static void c211(void) {
  double s = (double)1; one = 1;
  struct { char c; char f; char e; } x = {1, (char)1, 2};
  { float r = (float)(x.f *= s); P(211, 0, r) }
  P(211, 0, x.f)
  P(211, 0, x.c + x.e)
}
static void c212(void) {
  _Bool s = (_Bool)7; one = 1;
  struct { short c; struct { char h; unsigned f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned)30000;
  { long long r = (long long)(x->n[idx(1)].f[one] += s * 1); P(212, 0, r) }
  P(212, 0, y.n[1].f[1])
  P(212, 0, (y.n[1].f[1]) + 1)
  P(212, 0, sizeof(y.n[1].f[1]))
}
static void c213(void) {
  char s = (char)0x123456789ll; one = 1;
  unsigned long long x[3] = {(unsigned long long)7, (unsigned long long)7, (unsigned long long)7};
  { long long r = (long long)(++x[idx(1)]); P(213, 0, r) }
  P(213, 0, x[1])
}
static void c214(void) {
  double s = (double)-0x123456789ll; one = 1;
  struct { char c; double f; char e; } x = {1, (double)0, 2};
  { double r = (double)((x.f)--); P(214, 0, r) }
  P(214, 0, x.f)
  P(214, 0, x.c + x.e)
}
static void c215(void) {
  int s = (int)-0x123456789ll; one = 1;
  signed char x = (signed char)200;
  { double r = (double)((x)++); P(215, 0, r) }
  P(215, 0, x)
}
static void c216(void) {
  double s = (double)2; one = 1;
  unsigned char x[3] = {(unsigned char)20, (unsigned char)20, (unsigned char)20};
  { long long r = (long long)((x[idx(1)])--); P(216, 0, r) }
  P(216, 0, x[1])
}
static void c217(void) {
  unsigned s = (unsigned)-3; one = 1;
  long y = (long)3, *z = &y, **x = &z;
  { double r = (double)(**x *= s + one); P(217, 0, r) }
  P(217, 0, **x)
  P(217, 0, (**x) + 1)
  P(217, 0, sizeof(**x))
}
static void c218(void) {
  unsigned char s = (unsigned char)-0x123456789ll; one = 1;
  unsigned long long x = (unsigned long long)100;
  { unsigned char r = (unsigned char)(x += s); P(218, 0, r) }
  P(218, 0, x)
}
static void c219(void) {
  double s = (double)3; one = 1;
  struct { short p : 3; short f : 9; unsigned q : 2; } x = {1, (short)1, 1};
  { float r = (float)(x.f /= s * 1); P(219, 0, r) }
  P(219, 0, x.f)
  P(219, 0, x.p + x.q * 10)
  P(219, 0, ((int)x.f) + 1)
  P(219, 0, sizeof(x))
}
static void c220(void) {
  unsigned char s = (unsigned char)0; one = 1;
  struct { char c; float f; char e; } x = {1, (float)7, 2};
  { double r = (double)(--x.f); P(220, 0, r) }
  P(220, 0, x.f)
  P(220, 0, x.c + x.e)
  P(220, 0, (x.f) + 1)
  P(220, 0, sizeof(x.f))
}
static void c221(void) {
  float s = (float)-1; one = 1;
  float y[4] = {(float)2147483647, (float)2147483647, (float)2147483647, 1}, *x = y;
  { double r = (double)((*x++)--); P(221, 0, r) }
  P(221, 0, y[0])
  P(221, 0, x - y)
  P(221, 0, y[1])
}
static void c222(void) {
  long long s = (long long)-0x123456789ll; one = 1;
  struct { char c; double f; char e; } x = {1, (double)127, 2};
  { double r = (double)((x.f)++); P(222, 0, r) }
  P(222, 0, x.f)
  P(222, 0, x.c + x.e)
}
static void c223(void) {
  unsigned long long s = (unsigned long long)3; one = 1;
  unsigned char y[4] = {(unsigned char)70000, (unsigned char)70000, (unsigned char)70000, 1}, *x = y;
  { double r = (double)(*x++ = s * 1); P(223, 0, r) }
  P(223, 0, y[0])
  P(223, 0, x - y)
  P(223, 0, y[1])
}
static void c224(void) {
  long s = (long)-129; one = 1;
  struct { char c; float f; char e; } x = {1, (float)-1, 2};
  { double r = (double)((x.f)--); P(224, 0, r) }
  P(224, 0, x.f)
  P(224, 0, x.c + x.e)
  P(224, 0, (x.f) + 1)
  P(224, 0, sizeof(x.f))
}
static void c225(void) {
  signed char s = (signed char)3; one = 1;
  struct { short c; struct { char h; int f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (int)0;
  { long long r = (long long)(x->n[idx(1)].f[one] >>= s); P(225, 0, r) }
  P(225, 0, y.n[1].f[1])
  P(225, 0, (y.n[1].f[1]) + 1)
  P(225, 0, sizeof(y.n[1].f[1]))
}
static void c226(void) {
  unsigned long s = (unsigned long)200; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)1, 1};
  { unsigned char r = (unsigned char)(--x.f); P(226, 0, r) }
  P(226, 0, x.f)
  P(226, 0, x.p + x.q * 10)
  P(226, 0, ((int)x.f) + 1)
  P(226, 0, sizeof(x))
}
static void c227(void) {
  char s = (char)1; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)2147483647, 1};
  { double r = (double)(x.f >>= s); P(227, 0, r) }
  P(227, 0, x.f)
  P(227, 0, x.p + x.q * 10)
  P(227, 0, ((int)x.f) + 1)
  P(227, 0, sizeof(x))
}
static void c228(void) {
  double s = (double)7; one = 1;
  float y = (float)-129, *x = &y;
  { double r = (double)(*x -= s + one); P(228, 0, r) }
  P(228, 0, *x)
}
static void c229(void) {
  unsigned s = (unsigned)7; one = 1;
  _Bool y = (_Bool)70000, *z = &y, **x = &z;
  { int r = (int)(**x += s + one); P(229, 0, r) }
  P(229, 0, **x)
}
static void c230(void) {
  char s = (char)0; one = 1;
  double y = (double)-0x123456789ll, *x = &y;
  { double r = (double)(*x += s); P(230, 0, r) }
  P(230, 0, *x)
  P(230, 0, (*x) + 1)
  P(230, 0, sizeof(*x))
}
static void c231(void) {
  _Bool s = (_Bool)2; one = 1;
  unsigned long long y[4] = {(unsigned long long)123456789, (unsigned long long)123456789, (unsigned long long)123456789, 1}, *x = y;
  { float r = (float)(*x++ >>= s); P(231, 0, r) }
  P(231, 0, y[0])
  P(231, 0, x - y)
  P(231, 0, y[1])
}
static void c232(void) {
  unsigned char s = (unsigned char)-0x123456789ll; one = 1;
  float x = (float)3;
  { double r = (double)(++x); P(232, 0, r) }
  P(232, 0, x)
  P(232, 0, (x) + 1)
  P(232, 0, sizeof(x))
}
static void c233(void) {
  unsigned s = (unsigned)200; one = 1;
  float y[4] = {(float)2147483647, (float)2147483647, (float)2147483647, 1}, *x = y;
  { double r = (double)(*x++ += s + one); P(233, 0, r) }
  P(233, 0, y[0])
  P(233, 0, x - y)
  P(233, 0, y[1])
}
static void c234(void) {
  signed char s = (signed char)100; one = 1;
  struct { unsigned p : 3; unsigned f : 7; unsigned q : 2; } x = {1, (unsigned)-129, 1};
  { long long r = (long long)(x.f %= s); P(234, 0, r) }
  P(234, 0, x.f)
  P(234, 0, x.p + x.q * 10)
  P(234, 0, ((int)x.f) + 1)
  P(234, 0, sizeof(x))
}
static void c235(void) {
  double s = (double)1; one = 1;
  struct { unsigned p : 3; unsigned f : 31; unsigned q : 2; } x = {1, (unsigned)1, 1};
  { int r = (int)(x.f /= s); P(235, 0, r) }
  P(235, 0, x.f)
  P(235, 0, x.p + x.q * 10)
  P(235, 0, ((int)x.f) + 1)
  P(235, 0, sizeof(x))
}
static void c236(void) {
  short s = (short)0; one = 1;
  unsigned short y = (unsigned short)-70000, *z = &y, **x = &z;
  { unsigned char r = (unsigned char)(**x >>= s); P(236, 0, r) }
  P(236, 0, **x)
}
static void c237(void) {
  unsigned short s = (unsigned short)1; one = 1;
  _Bool y[3] = {(_Bool)-70000, (_Bool)-70000, (_Bool)-70000}, *x = y;
  { float r = (float)(x[idx(one)] ^= s); P(237, 0, r) }
  P(237, 0, x[1])
}
static void c238(void) {
  int s = (int)-5; one = 1;
  double y[4] = {(double)2147483647, (double)2147483647, (double)2147483647, 1}, *x = y;
  { double r = (double)(*x++ /= s); P(238, 0, r) }
  P(238, 0, y[0])
  P(238, 0, x - y)
  P(238, 0, y[1])
  P(238, 0, (y[0]) + 1)
  P(238, 0, sizeof(y[0]))
}
static void c239(void) {
  int s = (int)3; one = 1;
  struct { short c; struct { char h; short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (short)2147483647;
  { unsigned r = (unsigned)(x->n[idx(1)].f[one] %= s); P(239, 0, r) }
  P(239, 0, y.n[1].f[1])
}
static void c240(void) {
  int s = (int)3; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)5, 1};
  { unsigned char r = (unsigned char)((x.f)++); P(240, 0, r) }
  P(240, 0, x.f)
  P(240, 0, x.p + x.q * 10)
}
static void c241(void) {
  short s = (short)0; one = 1;
  unsigned char y = (unsigned char)200, *z = &y, **x = &z;
  { unsigned char r = (unsigned char)(**x = s * 1); P(241, 0, r) }
  P(241, 0, **x)
  P(241, 0, (**x) + 1)
  P(241, 0, sizeof(**x))
}
static void c242(void) {
  double s = (double)0x123456789ll; one = 1;
  struct { char c; float f; char e; } x = {1, (float)0, 2};
  { double r = (double)(x.f += s + one); P(242, 0, r) }
  P(242, 0, x.f)
  P(242, 0, x.c + x.e)
}
static void c243(void) {
  long s = (long)-1; one = 1;
  unsigned short x = (unsigned short)2147483647;
  { unsigned r = (unsigned)((x)--); P(243, 0, r) }
  P(243, 0, x)
  P(243, 0, (x) + 1)
  P(243, 0, sizeof(x))
}
static void c244(void) {
  unsigned s = (unsigned)-1; one = 1;
  int x = (int)-1;
  { int r = (int)(x -= s * 1); P(244, 0, r) }
  P(244, 0, x)
}
static void c245(void) {
  unsigned s = (unsigned)-0x123456789ll; one = 1;
  unsigned long long y[3] = {(unsigned long long)70000, (unsigned long long)70000, (unsigned long long)70000}, *x = y;
  { int r = (int)((x[idx(one)])--); P(245, 0, r) }
  P(245, 0, x[1])
}
static void c246(void) {
  unsigned short s = (unsigned short)30000; one = 1;
  char y = (char)-129, *x = &y;
  { unsigned r = (unsigned)(*x += s); P(246, 0, r) }
  P(246, 0, *x)
}
static void c247(void) {
  unsigned short s = (unsigned short)200; one = 1;
  unsigned short y[3] = {(unsigned short)-1, (unsigned short)-1, (unsigned short)-1}, *x = y;
  { long long r = (long long)(x[idx(one)] ^= s + one); P(247, 0, r) }
  P(247, 0, x[1])
  P(247, 0, (x[1]) + 1)
  P(247, 0, sizeof(x[1]))
}
static void c248(void) {
  long s = (long)1; one = 1;
  struct { char c; unsigned long long f; char e; } x = {1, (unsigned long long)100, 2};
  { double r = (double)(x.f <<= s); P(248, 0, r) }
  P(248, 0, x.f)
  P(248, 0, x.c + x.e)
}
static void c249(void) {
  int s = (int)-3; one = 1;
  unsigned short y = (unsigned short)3, *z = &y, **x = &z;
  { double r = (double)(**x *= s + one); P(249, 0, r) }
  P(249, 0, **x)
}
static void c250(void) {
  unsigned long long s = (unsigned long long)2147483647; one = 1;
  long long y[3] = {(long long)123456789, (long long)123456789, (long long)123456789}, *x = y;
  { double r = (double)(x[idx(one)] = s + one); P(250, 0, r) }
  P(250, 0, x[1])
  P(250, 0, (x[1]) + 1)
  P(250, 0, sizeof(x[1]))
}
static void c251(void) {
  int s = (int)200; one = 1;
  unsigned long long y = (unsigned long long)70000, *x = &y;
  { double r = (double)(*x += s); P(251, 0, r) }
  P(251, 0, *x)
}
static void c252(void) {
  unsigned char s = (unsigned char)-129; one = 1;
  static unsigned long x; x = (unsigned long)123456789;
  { unsigned r = (unsigned)(x = s + one); P(252, 0, r) }
  P(252, 0, x)
}
static void c253(void) {
  short s = (short)123456789; one = 1;
  float y[4] = {(float)0, (float)0, (float)0, 1}, *x = y;
  { double r = (double)(*x++ += s + one); P(253, 0, r) }
  P(253, 0, y[0])
  P(253, 0, x - y)
  P(253, 0, y[1])
  P(253, 0, (y[0]) + 1)
  P(253, 0, sizeof(y[0]))
}
static void c254(void) {
  unsigned char s = (unsigned char)11; one = 1;
  signed char x = (signed char)7;
  { long long r = (long long)(x *= s * 1); P(254, 0, r) }
  P(254, 0, x)
}
static void c255(void) {
  long long s = (long long)2; one = 1;
  struct { int p : 3; int f : 17; unsigned q : 2; } x = {1, (int)1, 1};
  { unsigned char r = (unsigned char)(x.f <<= s); P(255, 0, r) }
  P(255, 0, x.f)
  P(255, 0, x.p + x.q * 10)
}
static void c256(void) {
  long long s = (long long)7; one = 1;
  float x = (float)30000;
  { double r = (double)(x = s * 1); P(256, 0, r) }
  P(256, 0, x)
  P(256, 0, (x) + 1)
  P(256, 0, sizeof(x))
}
static void c257(void) {
  long long s = (long long)100; one = 1;
  unsigned long long x[3] = {(unsigned long long)1, (unsigned long long)1, (unsigned long long)1};
  { float r = (float)(x[idx(1)] %= s); P(257, 0, r) }
  P(257, 0, x[1])
  P(257, 0, (x[1]) + 1)
  P(257, 0, sizeof(x[1]))
}
static void c258(void) {
  long s = (long)0; one = 1;
  float y = (float)-0x123456789ll, *x = &y;
  { double r = (double)(*x += s * 1); P(258, 0, r) }
  P(258, 0, *x)
}
static void c259(void) {
  unsigned short s = (unsigned short)1; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)100, 1};
  { long long r = (long long)(x.f ^= s); P(259, 0, r) }
  P(259, 0, x.f)
  P(259, 0, x.p + x.q * 10)
}
static void c260(void) {
  long s = (long)0; one = 1;
  struct { unsigned p : 3; unsigned f : 31; unsigned q : 2; } x = {1, (unsigned)100, 1};
  { double r = (double)(x.f <<= s); P(260, 0, r) }
  P(260, 0, x.f)
  P(260, 0, x.p + x.q * 10)
  P(260, 0, ((int)x.f) + 1)
  P(260, 0, sizeof(x))
}
static void c261(void) {
  unsigned s = (unsigned)100; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)127, 1};
  { float r = (float)(x.f /= s); P(261, 0, r) }
  P(261, 0, x.f)
  P(261, 0, x.p + x.q * 10)
  P(261, 0, ((int)x.f) + 1)
  P(261, 0, sizeof(x))
}
static void c262(void) {
  double s = (double)3; one = 1;
  unsigned char y[4] = {(unsigned char)5, (unsigned char)5, (unsigned char)5, 1}, *x = y;
  { double r = (double)(*x++ += s); P(262, 0, r) }
  P(262, 0, y[0])
  P(262, 0, x - y)
  P(262, 0, y[1])
}
static void c263(void) {
  float s = (float)3; one = 1;
  struct { char c; unsigned char f; char e; } x = {1, (unsigned char)5, 2};
  { int r = (int)(x.f /= s); P(263, 0, r) }
  P(263, 0, x.f)
  P(263, 0, x.c + x.e)
}
static void c264(void) {
  float s = (float)2; one = 1;
  unsigned long long y[4] = {(unsigned long long)20, (unsigned long long)20, (unsigned long long)20, 1}, *x = y;
  { unsigned r = (unsigned)(++(*x++)); P(264, 0, r) }
  P(264, 0, y[0])
  P(264, 0, x - y)
  P(264, 0, y[1])
  P(264, 0, (y[0]) + 1)
  P(264, 0, sizeof(y[0]))
}
static void c265(void) {
  double s = (double)1; one = 1;
  signed char x[3] = {(signed char)20, (signed char)20, (signed char)20};
  { unsigned r = (unsigned)(x[idx(1)] += s * 1); P(265, 0, r) }
  P(265, 0, x[1])
}
static void c266(void) {
  short s = (short)-70000; one = 1;
  struct { char c; double f; char e; } x = {1, (double)70000, 2};
  { double r = (double)((x.f)--); P(266, 0, r) }
  P(266, 0, x.f)
  P(266, 0, x.c + x.e)
}
static void c267(void) {
  unsigned long long s = (unsigned long long)1; one = 1;
  unsigned char x[3] = {(unsigned char)1, (unsigned char)1, (unsigned char)1};
  { double r = (double)(x[idx(1)] += s * 1); P(267, 0, r) }
  P(267, 0, x[1])
  P(267, 0, (x[1]) + 1)
  P(267, 0, sizeof(x[1]))
}
static void c268(void) {
  char s = (char)123456789; one = 1;
  static double x; x = (double)0;
  { double r = (double)(--x); P(268, 0, r) }
  P(268, 0, x)
}
static void c269(void) {
  float s = (float)1; one = 1;
  _Bool x = (_Bool)5;
  { long long r = (long long)(x = s + one); P(269, 0, r) }
  P(269, 0, x)
  P(269, 0, (x) + 1)
  P(269, 0, sizeof(x))
}
static void c270(void) {
  long long s = (long long)100; one = 1;
  double y[4] = {(double)-0x123456789ll, (double)-0x123456789ll, (double)-0x123456789ll, 1}, *x = y;
  { double r = (double)(*x++ += s); P(270, 0, r) }
  P(270, 0, y[0])
  P(270, 0, x - y)
  P(270, 0, y[1])
}
static void c271(void) {
  double s = (double)3; one = 1;
  struct { char c; long long f; char e; } x = {1, (long long)5, 2};
  { unsigned char r = (unsigned char)((x.f)++); P(271, 0, r) }
  P(271, 0, x.f)
  P(271, 0, x.c + x.e)
  P(271, 0, (x.f) + 1)
  P(271, 0, sizeof(x.f))
}
static void c272(void) {
  double s = (double)3; one = 1;
  struct { short p : 3; short f : 9; unsigned q : 2; } x = {1, (short)20, 1};
  { int r = (int)(x.f *= s + one); P(272, 0, r) }
  P(272, 0, x.f)
  P(272, 0, x.p + x.q * 10)
}
static void c273(void) {
  double s = (double)3; one = 1;
  struct { short p : 3; short f : 9; unsigned q : 2; } x = {1, (short)5, 1};
  { int r = (int)(x.f = s + one); P(273, 0, r) }
  P(273, 0, x.f)
  P(273, 0, x.p + x.q * 10)
  P(273, 0, ((int)x.f) + 1)
  P(273, 0, sizeof(x))
}
static void c274(void) {
  long s = (long)0; one = 1;
  int y[3] = {(int)200, (int)200, (int)200}, *x = y;
  { long long r = (long long)(x[idx(one)] >>= s); P(274, 0, r) }
  P(274, 0, x[1])
}
static void c275(void) {
  signed char s = (signed char)3; one = 1;
  float y[3] = {(float)-1, (float)-1, (float)-1}, *x = y;
  { double r = (double)((x[idx(one)])--); P(275, 0, r) }
  P(275, 0, x[1])
}
static void c276(void) {
  signed char s = (signed char)-100; one = 1;
  signed char y = (signed char)0x123456789ll, *z = &y, **x = &z;
  { double r = (double)(**x |= s); P(276, 0, r) }
  P(276, 0, **x)
}
static void c277(void) {
  double s = (double)2; one = 1;
  long y = (long)20, *x = &y;
  { unsigned char r = (unsigned char)((*x)--); P(277, 0, r) }
  P(277, 0, *x)
}
static void c278(void) {
  int s = (int)1; one = 1;
  _Bool y[3] = {(_Bool)7, (_Bool)7, (_Bool)7}, *x = y;
  { int r = (int)(x[idx(one)] &= s); P(278, 0, r) }
  P(278, 0, x[1])
}
static void c279(void) {
  short s = (short)-100; one = 1;
  double y[3] = {(double)3, (double)3, (double)3}, *x = y;
  { double r = (double)((x[idx(one)])--); P(279, 0, r) }
  P(279, 0, x[1])
  P(279, 0, (x[1]) + 1)
  P(279, 0, sizeof(x[1]))
}
static void c280(void) {
  float s = (float)2; one = 1;
  struct { char c; char f; char e; } x = {1, (char)5, 2};
  { unsigned r = (unsigned)(x.f *= s * 1); P(280, 0, r) }
  P(280, 0, x.f)
  P(280, 0, x.c + x.e)
}
static void c281(void) {
  short s = (short)100; one = 1;
  struct { char c; signed char f; char e; } x = {1, (signed char)-70000, 2};
  { unsigned char r = (unsigned char)(x.f /= s * 1); P(281, 0, r) }
  P(281, 0, x.f)
  P(281, 0, x.c + x.e)
}
static void c282(void) {
  double s = (double)100; one = 1;
  float y = (float)0x123456789ll, *z = &y, **x = &z;
  { double r = (double)(**x -= s); P(282, 0, r) }
  P(282, 0, **x)
  P(282, 0, (**x) + 1)
  P(282, 0, sizeof(**x))
}
static void c283(void) {
  _Bool s = (_Bool)100; one = 1;
  _Bool y = (_Bool)-0x123456789ll, *z = &y, **x = &z;
  { unsigned r = (unsigned)(**x /= s); P(283, 0, r) }
  P(283, 0, **x)
}
static void c284(void) {
  short s = (short)-70000; one = 1;
  struct { short c; struct { char h; _Bool f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (_Bool)0;
  { int r = (int)(x->n[idx(1)].f[one] -= s * 1); P(284, 0, r) }
  P(284, 0, y.n[1].f[1])
}
static void c285(void) {
  unsigned long s = (unsigned long)30000; one = 1;
  static signed char x; x = (signed char)0;
  { float r = (float)(x ^= s); P(285, 0, r) }
  P(285, 0, x)
}
static void c286(void) {
  unsigned char s = (unsigned char)3; one = 1;
  struct { int p : 3; int f : 5; unsigned q : 2; } x = {1, (int)-70000, 1};
  { int r = (int)(x.f += s); P(286, 0, r) }
  P(286, 0, x.f)
  P(286, 0, x.p + x.q * 10)
  P(286, 0, ((int)x.f) + 1)
  P(286, 0, sizeof(x))
}
static void c287(void) {
  double s = (double)3; one = 1;
  short y = (short)5, *z = &y, **x = &z;
  { float r = (float)(**x += s * 1); P(287, 0, r) }
  P(287, 0, **x)
}
static void c288(void) {
  int s = (int)2; one = 1;
  struct { unsigned p : 3; _Bool f : 1; unsigned q : 2; } x = {1, (_Bool)1, 1};
  { float r = (float)(x.f = s + one); P(288, 0, r) }
  P(288, 0, x.f)
  P(288, 0, x.p + x.q * 10)
}
static void c289(void) {
  unsigned long s = (unsigned long)100; one = 1;
  double x = (double)-129;
  { double r = (double)(++x); P(289, 0, r) }
  P(289, 0, x)
  P(289, 0, (x) + 1)
  P(289, 0, sizeof(x))
}
static void c290(void) {
  float s = (float)1; one = 1;
  struct { unsigned p : 3; unsigned f : 31; unsigned q : 2; } x = {1, (unsigned)1, 1};
  { double r = (double)(x.f = s); P(290, 0, r) }
  P(290, 0, x.f)
  P(290, 0, x.p + x.q * 10)
}
static void c291(void) {
  unsigned char s = (unsigned char)-3; one = 1;
  float x = (float)100;
  { double r = (double)(x *= s); P(291, 0, r) }
  P(291, 0, x)
}
static void c292(void) {
  unsigned long long s = (unsigned long long)70000; one = 1;
  struct { short p : 3; short f : 9; unsigned q : 2; } x = {1, (short)100, 1};
  { int r = (int)(x.f ^= s + one); P(292, 0, r) }
  P(292, 0, x.f)
  P(292, 0, x.p + x.q * 10)
}
static void c293(void) {
  double s = (double)-1; one = 1;
  float x[3] = {(float)123456789, (float)123456789, (float)123456789};
  { double r = (double)(x[idx(1)] += s); P(293, 0, r) }
  P(293, 0, x[1])
  P(293, 0, (x[1]) + 1)
  P(293, 0, sizeof(x[1]))
}
static void c294(void) {
  double s = (double)3; one = 1;
  struct { int p : 3; int f : 17; unsigned q : 2; } x = {1, (int)5, 1};
  { int r = (int)(x.f = s); P(294, 0, r) }
  P(294, 0, x.f)
  P(294, 0, x.p + x.q * 10)
}
static void c295(void) {
  float s = (float)2; one = 1;
  long y = (long)1, *x = &y;
  { float r = (float)(++*x); P(295, 0, r) }
  P(295, 0, *x)
  P(295, 0, (*x) + 1)
  P(295, 0, sizeof(*x))
}
static void c296(void) {
  int s = (int)-5; one = 1;
  struct { unsigned p : 3; _Bool f : 1; unsigned q : 2; } x = {1, (_Bool)70000, 1};
  { float r = (float)(x.f %= s); P(296, 0, r) }
  P(296, 0, x.f)
  P(296, 0, x.p + x.q * 10)
}
static void c297(void) {
  long long s = (long long)-100; one = 1;
  static long long x; x = (long long)-100;
  { unsigned r = (unsigned)((x)--); P(297, 0, r) }
  P(297, 0, x)
  P(297, 0, (x) + 1)
  P(297, 0, sizeof(x))
}
static void c298(void) {
  int s = (int)1; one = 1;
  struct { unsigned p : 3; unsigned f : 7; unsigned q : 2; } x = {1, (unsigned)1, 1};
  { unsigned char r = (unsigned char)(x.f /= s); P(298, 0, r) }
  P(298, 0, x.f)
  P(298, 0, x.p + x.q * 10)
  P(298, 0, ((int)x.f) + 1)
  P(298, 0, sizeof(x))
}
static void c299(void) {
  float s = (float)3; one = 1;
  struct { char c; long long f; char e; } x = {1, (long long)5, 2};
  { int r = (int)(++x.f); P(299, 0, r) }
  P(299, 0, x.f)
  P(299, 0, x.c + x.e)
}
static void c300(void) {
  int s = (int)30000; one = 1;
  struct { int p : 3; int f : 17; unsigned q : 2; } x = {1, (int)0, 1};
  { int r = (int)(x.f += s + one); P(300, 0, r) }
  P(300, 0, x.f)
  P(300, 0, x.p + x.q * 10)
}
static void c301(void) {
  _Bool s = (_Bool)3; one = 1;
  static long x; x = (long)-100;
  { int r = (int)(x += s); P(301, 0, r) }
  P(301, 0, x)
}
static void c302(void) {
  unsigned long long s = (unsigned long long)200; one = 1;
  long y = (long)-70000, *x = &y;
  { unsigned char r = (unsigned char)(*x |= s); P(302, 0, r) }
  P(302, 0, *x)
  P(302, 0, (*x) + 1)
  P(302, 0, sizeof(*x))
}
static void c303(void) {
  _Bool s = (_Bool)-0x123456789ll; one = 1;
  unsigned x = (unsigned)3;
  { float r = (float)(x -= s + one); P(303, 0, r) }
  P(303, 0, x)
}
static void c304(void) {
  int s = (int)-3; one = 1;
  struct { unsigned p : 3; unsigned f : 31; unsigned q : 2; } x = {1, (unsigned)100, 1};
  { unsigned r = (unsigned)(x.f *= s); P(304, 0, r) }
  P(304, 0, x.f)
  P(304, 0, x.p + x.q * 10)
}
static void c305(void) {
  float s = (float)1; one = 1;
  struct { short c; struct { char h; long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (long)20;
  { int r = (int)(++x->n[idx(1)].f[one]); P(305, 0, r) }
  P(305, 0, y.n[1].f[1])
  P(305, 0, (y.n[1].f[1]) + 1)
  P(305, 0, sizeof(y.n[1].f[1]))
}
static void c306(void) {
  long s = (long)30000; one = 1;
  static double x; x = (double)-0x123456789ll;
  { double r = (double)(x = s * 1); P(306, 0, r) }
  P(306, 0, x)
}
static void c307(void) {
  int s = (int)-5; one = 1;
  unsigned long long y = (unsigned long long)100, *x = &y;
  { int r = (int)(*x /= s + one); P(307, 0, r) }
  P(307, 0, *x)
}
static void c308(void) {
  double s = (double)1; one = 1;
  char y[3] = {(char)90, (char)90, (char)90}, *x = y;
  { double r = (double)(x[idx(one)] -= s * 1); P(308, 0, r) }
  P(308, 0, x[1])
}
static void c309(void) {
  unsigned long long s = (unsigned long long)7; one = 1;
  struct { short c; struct { char h; long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (long)30000;
  { long long r = (long long)(x->n[idx(1)].f[one] += s * 1); P(309, 0, r) }
  P(309, 0, y.n[1].f[1])
}
static void c310(void) {
  unsigned char s = (unsigned char)0; one = 1;
  _Bool x = (_Bool)3;
  { unsigned r = (unsigned)(x <<= s); P(310, 0, r) }
  P(310, 0, x)
  P(310, 0, (x) + 1)
  P(310, 0, sizeof(x))
}
static void c311(void) {
  double s = (double)2; one = 1;
  unsigned short y = (unsigned short)5, *x = &y;
  { unsigned char r = (unsigned char)(*x += s); P(311, 0, r) }
  P(311, 0, *x)
  P(311, 0, (*x) + 1)
  P(311, 0, sizeof(*x))
}
static void c312(void) {
  int s = (int)3; one = 1;
  struct { unsigned p : 3; unsigned f : 7; unsigned q : 2; } x = {1, (unsigned)20, 1};
  { unsigned r = (unsigned)(x.f += s * 1); P(312, 0, r) }
  P(312, 0, x.f)
  P(312, 0, x.p + x.q * 10)
}
static void c313(void) {
  int s = (int)2; one = 1;
  struct { int p : 3; int f : 5; unsigned q : 2; } x = {1, (int)1, 1};
  { int r = (int)((x.f)++); P(313, 0, r) }
  P(313, 0, x.f)
  P(313, 0, x.p + x.q * 10)
  P(313, 0, ((int)x.f) + 1)
  P(313, 0, sizeof(x))
}
static void c314(void) {
  int s = (int)1; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)90, 1};
  { int r = (int)(x.f -= s + one); P(314, 0, r) }
  P(314, 0, x.f)
  P(314, 0, x.p + x.q * 10)
}
static void c315(void) {
  unsigned long long s = (unsigned long long)0; one = 1;
  double y = (double)-129, *z = &y, **x = &z;
  { double r = (double)((**x)++); P(315, 0, r) }
  P(315, 0, **x)
  P(315, 0, (**x) + 1)
  P(315, 0, sizeof(**x))
}
static void c316(void) {
  float s = (float)-0x123456789ll; one = 1;
  struct { short c; struct { char h; float f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (float)-70000;
  { double r = (double)(x->n[idx(1)].f[one] += s); P(316, 0, r) }
  P(316, 0, y.n[1].f[1])
}
static void c317(void) {
  long s = (long)1; one = 1;
  char y[4] = {(char)100, (char)100, (char)100, 1}, *x = y;
  { long long r = (long long)(*x++ ^= s); P(317, 0, r) }
  P(317, 0, y[0])
  P(317, 0, x - y)
  P(317, 0, y[1])
  P(317, 0, (y[0]) + 1)
  P(317, 0, sizeof(y[0]))
}
static void c318(void) {
  unsigned s = (unsigned)-5; one = 1;
  struct { short c; struct { char h; double f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (double)200;
  { double r = (double)(x->n[idx(1)].f[one] /= s); P(318, 0, r) }
  P(318, 0, y.n[1].f[1])
}
static void c319(void) {
  char s = (char)200; one = 1;
  _Bool y = (_Bool)70000, *x = &y;
  { float r = (float)(*x = s + one); P(319, 0, r) }
  P(319, 0, *x)
}
static void c320(void) {
  unsigned s = (unsigned)1; one = 1;
  struct { char c; double f; char e; } x = {1, (double)100, 2};
  { double r = (double)(x.f += s + one); P(320, 0, r) }
  P(320, 0, x.f)
  P(320, 0, x.c + x.e)
  P(320, 0, (x.f) + 1)
  P(320, 0, sizeof(x.f))
}
static void c321(void) {
  float s = (float)2; one = 1;
  int x = (int)5;
  { unsigned char r = (unsigned char)((x)++); P(321, 0, r) }
  P(321, 0, x)
}
static void c322(void) {
  int s = (int)7; one = 1;
  unsigned short y = (unsigned short)0x123456789ll, *x = &y;
  { unsigned char r = (unsigned char)(*x |= s + one); P(322, 0, r) }
  P(322, 0, *x)
  P(322, 0, (*x) + 1)
  P(322, 0, sizeof(*x))
}
static void c323(void) {
  double s = (double)3; one = 1;
  unsigned long y = (unsigned long)1, *x = &y;
  { unsigned r = (unsigned)(--*x); P(323, 0, r) }
  P(323, 0, *x)
}
static void c324(void) {
  unsigned s = (unsigned)100; one = 1;
  long y[4] = {(long)0x123456789ll, (long)0x123456789ll, (long)0x123456789ll, 1}, *x = y;
  { int r = (int)(*x++ %= s); P(324, 0, r) }
  P(324, 0, y[0])
  P(324, 0, x - y)
  P(324, 0, y[1])
}
static void c325(void) {
  unsigned s = (unsigned)-70000; one = 1;
  float y[4] = {(float)2147483647, (float)2147483647, (float)2147483647, 1}, *x = y;
  { double r = (double)(*x++ -= s); P(325, 0, r) }
  P(325, 0, y[0])
  P(325, 0, x - y)
  P(325, 0, y[1])
}
static void c326(void) {
  double s = (double)1; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)20, 1};
  { float r = (float)(x.f = s * 1); P(326, 0, r) }
  P(326, 0, x.f)
  P(326, 0, x.p + x.q * 10)
}
static void c327(void) {
  unsigned long s = (unsigned long)1; one = 1;
  short y[4] = {(short)100, (short)100, (short)100, 1}, *x = y;
  { unsigned r = (unsigned)((*x++)++); P(327, 0, r) }
  P(327, 0, y[0])
  P(327, 0, x - y)
  P(327, 0, y[1])
  P(327, 0, (y[0]) + 1)
  P(327, 0, sizeof(y[0]))
}
static void c328(void) {
  float s = (float)-129; one = 1;
  double x = (double)70000;
  { double r = (double)(x = s); P(328, 0, r) }
  P(328, 0, x)
}
static void c329(void) {
  unsigned long long s = (unsigned long long)7; one = 1;
  struct { char c; float f; char e; } x = {1, (float)200, 2};
  { double r = (double)(x.f -= s + one); P(329, 0, r) }
  P(329, 0, x.f)
  P(329, 0, x.c + x.e)
}
static void c330(void) {
  unsigned long s = (unsigned long)0x123456789ll; one = 1;
  long y[3] = {(long)-1, (long)-1, (long)-1}, *x = y;
  { long long r = (long long)((x[idx(one)])--); P(330, 0, r) }
  P(330, 0, x[1])
  P(330, 0, (x[1]) + 1)
  P(330, 0, sizeof(x[1]))
}
static void c331(void) {
  _Bool s = (_Bool)-1; one = 1;
  float y[3] = {(float)200, (float)200, (float)200}, *x = y;
  { double r = (double)(x[idx(one)] += s * 1); P(331, 0, r) }
  P(331, 0, x[1])
}
static void c332(void) {
  long s = (long)7; one = 1;
  char y = (char)127, *z = &y, **x = &z;
  { unsigned r = (unsigned)(**x = s); P(332, 0, r) }
  P(332, 0, **x)
}
static void c333(void) {
  long s = (long)1; one = 1;
  static char x; x = (char)100;
  { float r = (float)(x -= s * 1); P(333, 0, r) }
  P(333, 0, x)
}
static void c334(void) {
  unsigned s = (unsigned)2; one = 1;
  unsigned long y[3] = {(unsigned long)123456789, (unsigned long)123456789, (unsigned long)123456789}, *x = y;
  { float r = (float)(x[idx(one)] >>= s); P(334, 0, r) }
  P(334, 0, x[1])
  P(334, 0, (x[1]) + 1)
  P(334, 0, sizeof(x[1]))
}
static void c335(void) {
  char s = (char)2147483647; one = 1;
  int x[3] = {(int)127, (int)127, (int)127};
  { unsigned r = (unsigned)((x[idx(1)])++); P(335, 0, r) }
  P(335, 0, x[1])
}
static void c336(void) {
  char s = (char)-129; one = 1;
  signed char x = (signed char)-129;
  { unsigned char r = (unsigned char)((x)++); P(336, 0, r) }
  P(336, 0, x)
  P(336, 0, (x) + 1)
  P(336, 0, sizeof(x))
}
static void c337(void) {
  char s = (char)-0x123456789ll; one = 1;
  unsigned x[3] = {(unsigned)100, (unsigned)100, (unsigned)100};
  { long long r = (long long)(x[idx(1)] -= s); P(337, 0, r) }
  P(337, 0, x[1])
}
static void c338(void) {
  double s = (double)0; one = 1;
  double y = (double)2147483647, *z = &y, **x = &z;
  { double r = (double)(**x += s); P(338, 0, r) }
  P(338, 0, **x)
}
static void c339(void) {
  signed char s = (signed char)30000; one = 1;
  struct { short c; struct { char h; signed char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (signed char)-100;
  { unsigned char r = (unsigned char)(x->n[idx(1)].f[one] -= s + one); P(339, 0, r) }
  P(339, 0, y.n[1].f[1])
}
static void c340(void) {
  long long s = (long long)-0x123456789ll; one = 1;
  struct { char c; float f; char e; } x = {1, (float)-1, 2};
  { double r = (double)(x.f -= s); P(340, 0, r) }
  P(340, 0, x.f)
  P(340, 0, x.c + x.e)
}
static void c341(void) {
  long long s = (long long)0x123456789ll; one = 1;
  struct { int p : 3; int f : 17; unsigned q : 2; } x = {1, (int)127, 1};
  { long long r = (long long)((x.f)++); P(341, 0, r) }
  P(341, 0, x.f)
  P(341, 0, x.p + x.q * 10)
  P(341, 0, ((int)x.f) + 1)
  P(341, 0, sizeof(x))
}
static void c342(void) {
  int s = (int)127; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)-0x123456789ll, 1};
  { double r = (double)((x.f)++); P(342, 0, r) }
  P(342, 0, x.f)
  P(342, 0, x.p + x.q * 10)
}
static void c343(void) {
  unsigned long long s = (unsigned long long)-0x123456789ll; one = 1;
  static signed char x; x = (signed char)-1;
  { unsigned char r = (unsigned char)(--x); P(343, 0, r) }
  P(343, 0, x)
}
static void c344(void) {
  float s = (float)1; one = 1;
  short y[3] = {(short)20, (short)20, (short)20}, *x = y;
  { unsigned char r = (unsigned char)((x[idx(one)])--); P(344, 0, r) }
  P(344, 0, x[1])
}
static void c345(void) {
  int s = (int)70000; one = 1;
  struct { char c; long f; char e; } x = {1, (long)70000, 2};
  { unsigned char r = (unsigned char)(x.f += s); P(345, 0, r) }
  P(345, 0, x.f)
  P(345, 0, x.c + x.e)
}
static void c346(void) {
  int s = (int)30000; one = 1;
  struct { short c; struct { char h; int f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (int)127;
  { long long r = (long long)(x->n[idx(1)].f[one] &= s); P(346, 0, r) }
  P(346, 0, y.n[1].f[1])
}
static void c347(void) {
  unsigned long long s = (unsigned long long)1; one = 1;
  struct { char c; float f; char e; } x = {1, (float)30000, 2};
  { double r = (double)(++x.f); P(347, 0, r) }
  P(347, 0, x.f)
  P(347, 0, x.c + x.e)
}
static void c348(void) {
  unsigned short s = (unsigned short)2147483647; one = 1;
  unsigned char x = (unsigned char)7;
  { unsigned char r = (unsigned char)(x |= s * 1); P(348, 0, r) }
  P(348, 0, x)
  P(348, 0, (x) + 1)
  P(348, 0, sizeof(x))
}
static void c349(void) {
  unsigned short s = (unsigned short)200; one = 1;
  double y = (double)2147483647, *z = &y, **x = &z;
  { double r = (double)(**x += s); P(349, 0, r) }
  P(349, 0, **x)
}
static void c350(void) {
  double s = (double)3; one = 1;
  short x[3] = {(short)20, (short)20, (short)20};
  { long long r = (long long)(x[idx(1)] *= s * 1); P(350, 0, r) }
  P(350, 0, x[1])
  P(350, 0, (x[1]) + 1)
  P(350, 0, sizeof(x[1]))
}
static void c351(void) {
  float s = (float)1; one = 1;
  _Bool x = (_Bool)1;
  { double r = (double)(x = s); P(351, 0, r) }
  P(351, 0, x)
}
static void c352(void) {
  int s = (int)-5; one = 1;
  struct { short c; struct { char h; long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (long)7;
  { unsigned char r = (unsigned char)(x->n[idx(1)].f[one] %= s); P(352, 0, r) }
  P(352, 0, y.n[1].f[1])
}
static void c353(void) {
  float s = (float)1; one = 1;
  short y = (short)1, *x = &y;
  { double r = (double)((*x)--); P(353, 0, r) }
  P(353, 0, *x)
}
static void c354(void) {
  _Bool s = (_Bool)7; one = 1;
  struct { unsigned p : 3; unsigned f : 31; unsigned q : 2; } x = {1, (unsigned)-70000, 1};
  { double r = (double)(x.f /= s + one); P(354, 0, r) }
  P(354, 0, x.f)
  P(354, 0, x.p + x.q * 10)
}
static void c355(void) {
  float s = (float)3; one = 1;
  unsigned y = (unsigned)20, *z = &y, **x = &z;
  { unsigned char r = (unsigned char)(--**x); P(355, 0, r) }
  P(355, 0, **x)
}
static void c356(void) {
  short s = (short)70000; one = 1;
  long y[3] = {(long)3, (long)3, (long)3}, *x = y;
  { unsigned r = (unsigned)(--x[idx(one)]); P(356, 0, r) }
  P(356, 0, x[1])
}
static void c357(void) {
  double s = (double)2; one = 1;
  struct { char c; unsigned char f; char e; } x = {1, (unsigned char)5, 2};
  { int r = (int)(++x.f); P(357, 0, r) }
  P(357, 0, x.f)
  P(357, 0, x.c + x.e)
}
static void c358(void) {
  unsigned char s = (unsigned char)2; one = 1;
  struct { char c; unsigned long long f; char e; } x = {1, (unsigned long long)2147483647, 2};
  { unsigned r = (unsigned)(x.f >>= s); P(358, 0, r) }
  P(358, 0, x.f)
  P(358, 0, x.c + x.e)
  P(358, 0, (x.f) + 1)
  P(358, 0, sizeof(x.f))
}
static void c359(void) {
  double s = (double)3; one = 1;
  struct { short c; struct { char h; unsigned short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned short)20;
  { float r = (float)(++x->n[idx(1)].f[one]); P(359, 0, r) }
  P(359, 0, y.n[1].f[1])
  P(359, 0, (y.n[1].f[1]) + 1)
  P(359, 0, sizeof(y.n[1].f[1]))
}
static void c360(void) {
  char s = (char)3; one = 1;
  int x[3] = {(int)200, (int)200, (int)200};
  { unsigned r = (unsigned)(--x[idx(1)]); P(360, 0, r) }
  P(360, 0, x[1])
}
static void c361(void) {
  double s = (double)2; one = 1;
  unsigned short x = (unsigned short)20;
  { unsigned r = (unsigned)(--x); P(361, 0, r) }
  P(361, 0, x)
}
static void c362(void) {
  _Bool s = (_Bool)2147483647; one = 1;
  double y = (double)127, *z = &y, **x = &z;
  { double r = (double)((**x)--); P(362, 0, r) }
  P(362, 0, **x)
}
static void c363(void) {
  short s = (short)-100; one = 1;
  unsigned x = (unsigned)-100;
  { long long r = (long long)(x += s * 1); P(363, 0, r) }
  P(363, 0, x)
  P(363, 0, (x) + 1)
  P(363, 0, sizeof(x))
}
static void c364(void) {
  long s = (long)0; one = 1;
  char y[3] = {(char)127, (char)127, (char)127}, *x = y;
  { float r = (float)((x[idx(one)])--); P(364, 0, r) }
  P(364, 0, x[1])
}
static void c365(void) {
  float s = (float)200; one = 1;
  float x = (float)7;
  { double r = (double)(x = s * 1); P(365, 0, r) }
  P(365, 0, x)
}
static void c366(void) {
  double s = (double)1; one = 1;
  static double x; x = (double)1;
  { double r = (double)((x)--); P(366, 0, r) }
  P(366, 0, x)
}
static void c367(void) {
  _Bool s = (_Bool)2; one = 1;
  struct { unsigned p : 3; unsigned f : 7; unsigned q : 2; } x = {1, (unsigned)-129, 1};
  { float r = (float)(x.f >>= s); P(367, 0, r) }
  P(367, 0, x.f)
  P(367, 0, x.p + x.q * 10)
}
static void c368(void) {
  unsigned char s = (unsigned char)0; one = 1;
  struct { char c; _Bool f; char e; } x = {1, (_Bool)3, 2};
  { double r = (double)(x.f = s); P(368, 0, r) }
  P(368, 0, x.f)
  P(368, 0, x.c + x.e)
}
static void c369(void) {
  int s = (int)2; one = 1;
  struct { unsigned p : 3; _Bool f : 1; unsigned q : 2; } x = {1, (_Bool)20, 1};
  { unsigned r = (unsigned)(x.f = s); P(369, 0, r) }
  P(369, 0, x.f)
  P(369, 0, x.p + x.q * 10)
  P(369, 0, ((int)x.f) + 1)
  P(369, 0, sizeof(x))
}
static void c370(void) {
  double s = (double)2; one = 1;
  struct { char c; _Bool f; char e; } x = {1, (_Bool)20, 2};
  { unsigned r = (unsigned)(x.f *= s); P(370, 0, r) }
  P(370, 0, x.f)
  P(370, 0, x.c + x.e)
}
static void c371(void) {
  int s = (int)70000; one = 1;
  struct { unsigned p : 3; unsigned f : 7; unsigned q : 2; } x = {1, (unsigned)0x123456789ll, 1};
  { unsigned r = (unsigned)(x.f = s + one); P(371, 0, r) }
  P(371, 0, x.f)
  P(371, 0, x.p + x.q * 10)
}
static void c372(void) {
  float s = (float)1; one = 1;
  struct { short c; struct { char h; signed char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (signed char)20;
  { double r = (double)(--x->n[idx(1)].f[one]); P(372, 0, r) }
  P(372, 0, y.n[1].f[1])
}
static void c373(void) {
  unsigned short s = (unsigned short)-129; one = 1;
  signed char y = (signed char)123456789, *z = &y, **x = &z;
  { long long r = (long long)(**x += s); P(373, 0, r) }
  P(373, 0, **x)
  P(373, 0, (**x) + 1)
  P(373, 0, sizeof(**x))
}
static void c374(void) {
  unsigned s = (unsigned)7; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)70000, 1};
  { int r = (int)(x.f /= s); P(374, 0, r) }
  P(374, 0, x.f)
  P(374, 0, x.p + x.q * 10)
}
static void c375(void) {
  unsigned long s = (unsigned long)2; one = 1;
  int x[3] = {(int)3, (int)3, (int)3};
  { float r = (float)(x[idx(1)] <<= s); P(375, 0, r) }
  P(375, 0, x[1])
}
static void c376(void) {
  int s = (int)100; one = 1;
  struct { char c; short f; char e; } x = {1, (short)2147483647, 2};
  { long long r = (long long)(x.f %= s); P(376, 0, r) }
  P(376, 0, x.f)
  P(376, 0, x.c + x.e)
  P(376, 0, (x.f) + 1)
  P(376, 0, sizeof(x.f))
}
static void c377(void) {
  long s = (long)-70000; one = 1;
  struct { char c; double f; char e; } x = {1, (double)-129, 2};
  { double r = (double)(++x.f); P(377, 0, r) }
  P(377, 0, x.f)
  P(377, 0, x.c + x.e)
  P(377, 0, (x.f) + 1)
  P(377, 0, sizeof(x.f))
}
static void c378(void) {
  char s = (char)-3; one = 1;
  double y = (double)3, *x = &y;
  { double r = (double)(*x *= s); P(378, 0, r) }
  P(378, 0, *x)
  P(378, 0, (*x) + 1)
  P(378, 0, sizeof(*x))
}
static void c379(void) {
  int s = (int)70000; one = 1;
  struct { char c; double f; char e; } x = {1, (double)1, 2};
  { double r = (double)(++x.f); P(379, 0, r) }
  P(379, 0, x.f)
  P(379, 0, x.c + x.e)
}
static void c380(void) {
  int s = (int)-1; one = 1;
  _Bool y = (_Bool)30000, *z = &y, **x = &z;
  { long long r = (long long)(**x -= s + one); P(380, 0, r) }
  P(380, 0, **x)
}
static void c381(void) {
  signed char s = (signed char)100; one = 1;
  unsigned long y = (unsigned long)0, *x = &y;
  { double r = (double)(*x %= s); P(381, 0, r) }
  P(381, 0, *x)
}
static void c382(void) {
  double s = (double)1; one = 1;
  long y[4] = {(long)90, (long)90, (long)90, 1}, *x = y;
  { float r = (float)(*x++ -= s * 1); P(382, 0, r) }
  P(382, 0, y[0])
  P(382, 0, x - y)
  P(382, 0, y[1])
  P(382, 0, (y[0]) + 1)
  P(382, 0, sizeof(y[0]))
}
static void c383(void) {
  signed char s = (signed char)100; one = 1;
  long long y[3] = {(long long)0x123456789ll, (long long)0x123456789ll, (long long)0x123456789ll}, *x = y;
  { unsigned char r = (unsigned char)(x[idx(one)] /= s); P(383, 0, r) }
  P(383, 0, x[1])
}
static void c384(void) {
  long s = (long)5; one = 1;
  unsigned char y[3] = {(unsigned char)100, (unsigned char)100, (unsigned char)100}, *x = y;
  { float r = (float)(x[idx(one)] *= s); P(384, 0, r) }
  P(384, 0, x[1])
}
static void c385(void) {
  float s = (float)3; one = 1;
  unsigned char y[4] = {(unsigned char)1, (unsigned char)1, (unsigned char)1, 1}, *x = y;
  { float r = (float)(*x++ *= s * 1); P(385, 0, r) }
  P(385, 0, y[0])
  P(385, 0, x - y)
  P(385, 0, y[1])
}
static void c386(void) {
  double s = (double)100; one = 1;
  struct { char c; double f; char e; } x = {1, (double)70000, 2};
  { double r = (double)(x.f /= s + one); P(386, 0, r) }
  P(386, 0, x.f)
  P(386, 0, x.c + x.e)
}
static void c387(void) {
  char s = (char)-3; one = 1;
  struct { short c; struct { char h; float f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (float)7;
  { double r = (double)(x->n[idx(1)].f[one] *= s); P(387, 0, r) }
  P(387, 0, y.n[1].f[1])
  P(387, 0, (y.n[1].f[1]) + 1)
  P(387, 0, sizeof(y.n[1].f[1]))
}
static void c388(void) {
  unsigned long long s = (unsigned long long)100; one = 1;
  struct { short c; struct { char h; long long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (long long)2147483647;
  { int r = (int)(x->n[idx(1)].f[one] %= s); P(388, 0, r) }
  P(388, 0, y.n[1].f[1])
}
static void c389(void) {
  int s = (int)123456789; one = 1;
  unsigned short y[4] = {(unsigned short)7, (unsigned short)7, (unsigned short)7, 1}, *x = y;
  { long long r = (long long)((*x++)++); P(389, 0, r) }
  P(389, 0, y[0])
  P(389, 0, x - y)
  P(389, 0, y[1])
}
static void c390(void) {
  _Bool s = (_Bool)2; one = 1;
  struct { char c; char f; char e; } x = {1, (char)7, 2};
  { long long r = (long long)(x.f >>= s); P(390, 0, r) }
  P(390, 0, x.f)
  P(390, 0, x.c + x.e)
}
static void c391(void) {
  double s = (double)3; one = 1;
  struct { short c; struct { char h; _Bool f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (_Bool)1;
  { double r = (double)(x->n[idx(1)].f[one] += s); P(391, 0, r) }
  P(391, 0, y.n[1].f[1])
}
static void c392(void) {
  double s = (double)200; one = 1;
  struct { char c; double f; char e; } x = {1, (double)30000, 2};
  { double r = (double)(--x.f); P(392, 0, r) }
  P(392, 0, x.f)
  P(392, 0, x.c + x.e)
}
static void c393(void) {
  unsigned char s = (unsigned char)30000; one = 1;
  struct { int p : 3; int f : 5; unsigned q : 2; } x = {1, (int)123456789, 1};
  { long long r = (long long)(x.f = s); P(393, 0, r) }
  P(393, 0, x.f)
  P(393, 0, x.p + x.q * 10)
}
static void c394(void) {
  unsigned char s = (unsigned char)123456789; one = 1;
  struct { short c; struct { char h; _Bool f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (_Bool)100;
  { unsigned r = (unsigned)(x->n[idx(1)].f[one] += s * 1); P(394, 0, r) }
  P(394, 0, y.n[1].f[1])
}
static void c395(void) {
  short s = (short)1; one = 1;
  struct { int p : 3; int f : 17; unsigned q : 2; } x = {1, (int)1, 1};
  { float r = (float)(x.f += s); P(395, 0, r) }
  P(395, 0, x.f)
  P(395, 0, x.p + x.q * 10)
}
static void c396(void) {
  int s = (int)0x123456789ll; one = 1;
  struct { short c; struct { char h; int f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (int)0x123456789ll;
  { double r = (double)((x->n[idx(1)].f[one])++); P(396, 0, r) }
  P(396, 0, y.n[1].f[1])
  P(396, 0, (y.n[1].f[1]) + 1)
  P(396, 0, sizeof(y.n[1].f[1]))
}
static void c397(void) {
  float s = (float)2; one = 1;
  struct { short c; struct { char h; char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (char)20;
  { double r = (double)(x->n[idx(1)].f[one] += s); P(397, 0, r) }
  P(397, 0, y.n[1].f[1])
}
static void c398(void) {
  short s = (short)-1; one = 1;
  double y = (double)3, *x = &y;
  { double r = (double)(++*x); P(398, 0, r) }
  P(398, 0, *x)
}
static void c399(void) {
  int s = (int)3; one = 1;
  long long y[3] = {(long long)-129, (long long)-129, (long long)-129}, *x = y;
  { long long r = (long long)(x[idx(one)] += s); P(399, 0, r) }
  P(399, 0, x[1])
}
static void c400(void) {
  int s = (int)2; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)20, 1};
  { int r = (int)(++x.f); P(400, 0, r) }
  P(400, 0, x.f)
  P(400, 0, x.p + x.q * 10)
  P(400, 0, ((int)x.f) + 1)
  P(400, 0, sizeof(x))
}
static void c401(void) {
  float s = (float)3; one = 1;
  long long y = (long long)20, *z = &y, **x = &z;
  { long long r = (long long)((**x)++); P(401, 0, r) }
  P(401, 0, **x)
}
static void c402(void) {
  unsigned char s = (unsigned char)1; one = 1;
  static signed char x; x = (signed char)-1;
  { unsigned char r = (unsigned char)((x)++); P(402, 0, r) }
  P(402, 0, x)
}
static void c403(void) {
  double s = (double)3; one = 1;
  static unsigned long x; x = (unsigned long)1;
  { unsigned r = (unsigned)(++x); P(403, 0, r) }
  P(403, 0, x)
  P(403, 0, (x) + 1)
  P(403, 0, sizeof(x))
}
static void c404(void) {
  double s = (double)2; one = 1;
  long x[3] = {(long)20, (long)20, (long)20};
  { int r = (int)(x[idx(1)] = s + one); P(404, 0, r) }
  P(404, 0, x[1])
}
static void c405(void) {
  float s = (float)3; one = 1;
  unsigned x = (unsigned)1;
  { unsigned r = (unsigned)(++x); P(405, 0, r) }
  P(405, 0, x)
  P(405, 0, (x) + 1)
  P(405, 0, sizeof(x))
}
static void c406(void) {
  float s = (float)123456789; one = 1;
  struct { char c; float f; char e; } x = {1, (float)0x123456789ll, 2};
  { double r = (double)(x.f -= s + one); P(406, 0, r) }
  P(406, 0, x.f)
  P(406, 0, x.c + x.e)
}
static void c407(void) {
  short s = (short)70000; one = 1;
  struct { char c; float f; char e; } x = {1, (float)-70000, 2};
  { double r = (double)(x.f -= s); P(407, 0, r) }
  P(407, 0, x.f)
  P(407, 0, x.c + x.e)
}
static void c408(void) {
  _Bool s = (_Bool)70000; one = 1;
  static unsigned long long x; x = (unsigned long long)30000;
  { unsigned char r = (unsigned char)(x += s); P(408, 0, r) }
  P(408, 0, x)
}
static void c409(void) {
  double s = (double)2; one = 1;
  char y = (char)20, *x = &y;
  { unsigned r = (unsigned)(--*x); P(409, 0, r) }
  P(409, 0, *x)
}
static void c410(void) {
  long long s = (long long)200; one = 1;
  long long x = (long long)-70000;
  { int r = (int)((x)++); P(410, 0, r) }
  P(410, 0, x)
  P(410, 0, (x) + 1)
  P(410, 0, sizeof(x))
}
static void c411(void) {
  unsigned long long s = (unsigned long long)-1; one = 1;
  float y = (float)7, *x = &y;
  { double r = (double)(++*x); P(411, 0, r) }
  P(411, 0, *x)
}
static void c412(void) {
  long s = (long)-129; one = 1;
  short x = (short)7;
  { long long r = (long long)(++x); P(412, 0, r) }
  P(412, 0, x)
}
static void c413(void) {
  long long s = (long long)3; one = 1;
  _Bool x = (_Bool)-70000;
  { unsigned char r = (unsigned char)(x += s); P(413, 0, r) }
  P(413, 0, x)
  P(413, 0, (x) + 1)
  P(413, 0, sizeof(x))
}
static void c414(void) {
  int s = (int)-5; one = 1;
  long y[4] = {(long)1, (long)1, (long)1, 1}, *x = y;
  { long long r = (long long)(*x++ /= s); P(414, 0, r) }
  P(414, 0, y[0])
  P(414, 0, x - y)
  P(414, 0, y[1])
}
static void c415(void) {
  int s = (int)5; one = 1;
  struct { short p : 3; short f : 9; unsigned q : 2; } x = {1, (short)7, 1};
  { unsigned char r = (unsigned char)(x.f *= s); P(415, 0, r) }
  P(415, 0, x.f)
  P(415, 0, x.p + x.q * 10)
}
static void c416(void) {
  long s = (long)0; one = 1;
  short y[4] = {(short)30000, (short)30000, (short)30000, 1}, *x = y;
  { float r = (float)(*x++ >>= s); P(416, 0, r) }
  P(416, 0, y[0])
  P(416, 0, x - y)
  P(416, 0, y[1])
  P(416, 0, (y[0]) + 1)
  P(416, 0, sizeof(y[0]))
}
static void c417(void) {
  double s = (double)2; one = 1;
  static unsigned short x; x = (unsigned short)1;
  { double r = (double)(x *= s); P(417, 0, r) }
  P(417, 0, x)
}
static void c418(void) {
  int s = (int)100; one = 1;
  static int x; x = (int)70000;
  { unsigned char r = (unsigned char)(x %= s); P(418, 0, r) }
  P(418, 0, x)
}
static void c419(void) {
  short s = (short)100; one = 1;
  unsigned long long y[3] = {(unsigned long long)0x123456789ll, (unsigned long long)0x123456789ll, (unsigned long long)0x123456789ll}, *x = y;
  { float r = (float)(x[idx(one)] /= s); P(419, 0, r) }
  P(419, 0, x[1])
  P(419, 0, (x[1]) + 1)
  P(419, 0, sizeof(x[1]))
}
static void c420(void) {
  short s = (short)0x123456789ll; one = 1;
  struct { unsigned p : 3; unsigned f : 31; unsigned q : 2; } x = {1, (unsigned)7, 1};
  { int r = (int)(++x.f); P(420, 0, r) }
  P(420, 0, x.f)
  P(420, 0, x.p + x.q * 10)
}
static void c421(void) {
  unsigned s = (unsigned)2147483647; one = 1;
  unsigned long long y[3] = {(unsigned long long)2147483647, (unsigned long long)2147483647, (unsigned long long)2147483647}, *x = y;
  { long long r = (long long)(x[idx(one)] += s * 1); P(421, 0, r) }
  P(421, 0, x[1])
}
static void c422(void) {
  double s = (double)2; one = 1;
  unsigned long y = (unsigned long)1, *x = &y;
  { int r = (int)((*x)--); P(422, 0, r) }
  P(422, 0, *x)
}
static void c423(void) {
  long s = (long)11; one = 1;
  float x[3] = {(float)100, (float)100, (float)100};
  { double r = (double)(x[idx(1)] *= s); P(423, 0, r) }
  P(423, 0, x[1])
  P(423, 0, (x[1]) + 1)
  P(423, 0, sizeof(x[1]))
}
static void c424(void) {
  int s = (int)1; one = 1;
  struct { unsigned p : 3; _Bool f : 1; unsigned q : 2; } x = {1, (_Bool)5, 1};
  { long long r = (long long)(x.f = s); P(424, 0, r) }
  P(424, 0, x.f)
  P(424, 0, x.p + x.q * 10)
  P(424, 0, ((int)x.f) + 1)
  P(424, 0, sizeof(x))
}
static void c425(void) {
  float s = (float)3; one = 1;
  long y = (long)5, *x = &y;
  { unsigned r = (unsigned)((*x)--); P(425, 0, r) }
  P(425, 0, *x)
  P(425, 0, (*x) + 1)
  P(425, 0, sizeof(*x))
}
static void c426(void) {
  float s = (float)2; one = 1;
  signed char y[4] = {(signed char)5, (signed char)5, (signed char)5, 1}, *x = y;
  { unsigned char r = (unsigned char)(*x++ += s); P(426, 0, r) }
  P(426, 0, y[0])
  P(426, 0, x - y)
  P(426, 0, y[1])
}
static void c427(void) {
  unsigned long s = (unsigned long)2; one = 1;
  int x = (int)1;
  { unsigned char r = (unsigned char)(x <<= s); P(427, 0, r) }
  P(427, 0, x)
}
static void c428(void) {
  double s = (double)70000; one = 1;
  float y[3] = {(float)-129, (float)-129, (float)-129}, *x = y;
  { double r = (double)(x[idx(one)] = s + one); P(428, 0, r) }
  P(428, 0, x[1])
}
static void c429(void) {
  unsigned long s = (unsigned long)100; one = 1;
  struct { unsigned p : 3; unsigned f : 7; unsigned q : 2; } x = {1, (unsigned)0x123456789ll, 1};
  { long long r = (long long)(x.f %= s); P(429, 0, r) }
  P(429, 0, x.f)
  P(429, 0, x.p + x.q * 10)
}
static void c430(void) {
  long long s = (long long)7; one = 1;
  struct { char c; float f; char e; } x = {1, (float)30000, 2};
  { double r = (double)(x.f = s); P(430, 0, r) }
  P(430, 0, x.f)
  P(430, 0, x.c + x.e)
}
static void c431(void) {
  unsigned char s = (unsigned char)3; one = 1;
  struct { unsigned p : 3; _Bool f : 1; unsigned q : 2; } x = {1, (_Bool)200, 1};
  { double r = (double)(++x.f); P(431, 0, r) }
  P(431, 0, x.f)
  P(431, 0, x.p + x.q * 10)
}
static void c432(void) {
  _Bool s = (_Bool)7; one = 1;
  long y = (long)-100, *z = &y, **x = &z;
  { double r = (double)(**x += s); P(432, 0, r) }
  P(432, 0, **x)
  P(432, 0, (**x) + 1)
  P(432, 0, sizeof(**x))
}
static void c433(void) {
  char s = (char)11; one = 1;
  static char x; x = (char)100;
  { int r = (int)(x *= s); P(433, 0, r) }
  P(433, 0, x)
}
static void c434(void) {
  long long s = (long long)3; one = 1;
  unsigned long y[4] = {(unsigned long)7, (unsigned long)7, (unsigned long)7, 1}, *x = y;
  { double r = (double)(*x++ >>= s); P(434, 0, r) }
  P(434, 0, y[0])
  P(434, 0, x - y)
  P(434, 0, y[1])
}
static void c435(void) {
  char s = (char)100; one = 1;
  short x = (short)3;
  { int r = (int)(x -= s); P(435, 0, r) }
  P(435, 0, x)
}
static void c436(void) {
  signed char s = (signed char)3; one = 1;
  struct { char c; double f; char e; } x = {1, (double)-70000, 2};
  { double r = (double)((x.f)++); P(436, 0, r) }
  P(436, 0, x.f)
  P(436, 0, x.c + x.e)
  P(436, 0, (x.f) + 1)
  P(436, 0, sizeof(x.f))
}
static void c437(void) {
  long s = (long)-129; one = 1;
  static long long x; x = (long long)7;
  { float r = (float)(++x); P(437, 0, r) }
  P(437, 0, x)
}
static void c438(void) {
  unsigned long long s = (unsigned long long)0; one = 1;
  struct { char c; float f; char e; } x = {1, (float)-100, 2};
  { double r = (double)(x.f = s); P(438, 0, r) }
  P(438, 0, x.f)
  P(438, 0, x.c + x.e)
}
static void c439(void) {
  long long s = (long long)127; one = 1;
  unsigned long x = (unsigned long)2147483647;
  { float r = (float)(x ^= s * 1); P(439, 0, r) }
  P(439, 0, x)
}
static void c440(void) {
  long long s = (long long)5; one = 1;
  struct { char c; double f; char e; } x = {1, (double)7, 2};
  { double r = (double)(x.f *= s * 1); P(440, 0, r) }
  P(440, 0, x.f)
  P(440, 0, x.c + x.e)
}
static void c441(void) {
  float s = (float)3; one = 1;
  static _Bool x; x = (_Bool)5;
  { unsigned char r = (unsigned char)(x = s); P(441, 0, r) }
  P(441, 0, x)
}
static void c442(void) {
  double s = (double)0; one = 1;
  struct { char c; float f; char e; } x = {1, (float)3, 2};
  { double r = (double)(--x.f); P(442, 0, r) }
  P(442, 0, x.f)
  P(442, 0, x.c + x.e)
}
static void c443(void) {
  unsigned long s = (unsigned long)2; one = 1;
  unsigned char x[3] = {(unsigned char)100, (unsigned char)100, (unsigned char)100};
  { long long r = (long long)(x[idx(1)] >>= s); P(443, 0, r) }
  P(443, 0, x[1])
  P(443, 0, (x[1]) + 1)
  P(443, 0, sizeof(x[1]))
}
static void c444(void) {
  unsigned long s = (unsigned long)127; one = 1;
  unsigned long y[4] = {(unsigned long)-129, (unsigned long)-129, (unsigned long)-129, 1}, *x = y;
  { unsigned char r = (unsigned char)(*x++ += s * 1); P(444, 0, r) }
  P(444, 0, y[0])
  P(444, 0, x - y)
  P(444, 0, y[1])
  P(444, 0, (y[0]) + 1)
  P(444, 0, sizeof(y[0]))
}
static void c445(void) {
  short s = (short)100; one = 1;
  struct { char c; double f; char e; } x = {1, (double)-129, 2};
  { double r = (double)((x.f)--); P(445, 0, r) }
  P(445, 0, x.f)
  P(445, 0, x.c + x.e)
}
static void c446(void) {
  unsigned short s = (unsigned short)123456789; one = 1;
  unsigned x = (unsigned)100;
  { int r = (int)(++x); P(446, 0, r) }
  P(446, 0, x)
}
static void c447(void) {
  double s = (double)3; one = 1;
  unsigned x = (unsigned)1;
  { double r = (double)(++x); P(447, 0, r) }
  P(447, 0, x)
  P(447, 0, (x) + 1)
  P(447, 0, sizeof(x))
}
static void c448(void) {
  double s = (double)1; one = 1;
  struct { char c; signed char f; char e; } x = {1, (signed char)90, 2};
  { long long r = (long long)(x.f -= s + one); P(448, 0, r) }
  P(448, 0, x.f)
  P(448, 0, x.c + x.e)
}
static void c449(void) {
  unsigned s = (unsigned)-0x123456789ll; one = 1;
  short x = (short)123456789;
  { float r = (float)(x |= s * 1); P(449, 0, r) }
  P(449, 0, x)
  P(449, 0, (x) + 1)
  P(449, 0, sizeof(x))
}
static void c450(void) {
  unsigned short s = (unsigned short)0x123456789ll; one = 1;
  unsigned long long x[3] = {(unsigned long long)123456789, (unsigned long long)123456789, (unsigned long long)123456789};
  { float r = (float)((x[idx(1)])--); P(450, 0, r) }
  P(450, 0, x[1])
}
static void c451(void) {
  float s = (float)200; one = 1;
  double y = (double)2147483647, *x = &y;
  { double r = (double)(*x -= s); P(451, 0, r) }
  P(451, 0, *x)
}
static void c452(void) {
  signed char s = (signed char)200; one = 1;
  signed char x = (signed char)0;
  { double r = (double)((x)--); P(452, 0, r) }
  P(452, 0, x)
}
static void c453(void) {
  char s = (char)-1; one = 1;
  struct { int p : 3; int f : 17; unsigned q : 2; } x = {1, (int)30000, 1};
  { int r = (int)((x.f)++); P(453, 0, r) }
  P(453, 0, x.f)
  P(453, 0, x.p + x.q * 10)
}
static void c454(void) {
  unsigned short s = (unsigned short)123456789; one = 1;
  struct { char c; double f; char e; } x = {1, (double)-70000, 2};
  { double r = (double)(--x.f); P(454, 0, r) }
  P(454, 0, x.f)
  P(454, 0, x.c + x.e)
}
static void c455(void) {
  unsigned char s = (unsigned char)70000; one = 1;
  float y = (float)-0x123456789ll, *x = &y;
  { double r = (double)(*x -= s); P(455, 0, r) }
  P(455, 0, *x)
}
static void c456(void) {
  float s = (float)2; one = 1;
  struct { short c; struct { char h; unsigned short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned short)1;
  { long long r = (long long)(x->n[idx(1)].f[one] *= s + one); P(456, 0, r) }
  P(456, 0, y.n[1].f[1])
}
static void c457(void) {
  unsigned short s = (unsigned short)3; one = 1;
  long y = (long)200, *x = &y;
  { double r = (double)(*x >>= s); P(457, 0, r) }
  P(457, 0, *x)
  P(457, 0, (*x) + 1)
  P(457, 0, sizeof(*x))
}
static void c458(void) {
  long s = (long)-5; one = 1;
  struct { char c; unsigned long f; char e; } x = {1, (unsigned long)30000, 2};
  { float r = (float)(x.f /= s + one); P(458, 0, r) }
  P(458, 0, x.f)
  P(458, 0, x.c + x.e)
  P(458, 0, (x.f) + 1)
  P(458, 0, sizeof(x.f))
}
static void c459(void) {
  unsigned char s = (unsigned char)-100; one = 1;
  struct { short c; struct { char h; int f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (int)7;
  { unsigned r = (unsigned)(x->n[idx(1)].f[one] |= s); P(459, 0, r) }
  P(459, 0, y.n[1].f[1])
}
static void c460(void) {
  unsigned long s = (unsigned long)200; one = 1;
  double y = (double)-100, *z = &y, **x = &z;
  { double r = (double)(++**x); P(460, 0, r) }
  P(460, 0, **x)
  P(460, 0, (**x) + 1)
  P(460, 0, sizeof(**x))
}
static void c461(void) {
  unsigned s = (unsigned)2147483647; one = 1;
  struct { char c; double f; char e; } x = {1, (double)3, 2};
  { double r = (double)(x.f = s); P(461, 0, r) }
  P(461, 0, x.f)
  P(461, 0, x.c + x.e)
}
static void c462(void) {
  short s = (short)-0x123456789ll; one = 1;
  struct { int p : 3; int f : 17; unsigned q : 2; } x = {1, (int)70000, 1};
  { unsigned r = (unsigned)(x.f ^= s); P(462, 0, r) }
  P(462, 0, x.f)
  P(462, 0, x.p + x.q * 10)
}
static void c463(void) {
  long s = (long)3; one = 1;
  static unsigned short x; x = (unsigned short)200;
  { unsigned r = (unsigned)(x /= s); P(463, 0, r) }
  P(463, 0, x)
}
static void c464(void) {
  unsigned char s = (unsigned char)1; one = 1;
  struct { char c; double f; char e; } x = {1, (double)-70000, 2};
  { double r = (double)((x.f)--); P(464, 0, r) }
  P(464, 0, x.f)
  P(464, 0, x.c + x.e)
}
static void c465(void) {
  double s = (double)2; one = 1;
  unsigned short y[4] = {(unsigned short)1, (unsigned short)1, (unsigned short)1, 1}, *x = y;
  { long long r = (long long)(++(*x++)); P(465, 0, r) }
  P(465, 0, y[0])
  P(465, 0, x - y)
  P(465, 0, y[1])
}
static void c466(void) {
  _Bool s = (_Bool)-100; one = 1;
  long x = (long)127;
  { float r = (float)(++x); P(466, 0, r) }
  P(466, 0, x)
}
static void c467(void) {
  long long s = (long long)7; one = 1;
  static unsigned short x; x = (unsigned short)70000;
  { int r = (int)(x %= s); P(467, 0, r) }
  P(467, 0, x)
}
static void c468(void) {
  double s = (double)3; one = 1;
  unsigned short y[3] = {(unsigned short)90, (unsigned short)90, (unsigned short)90}, *x = y;
  { unsigned char r = (unsigned char)(x[idx(one)] -= s); P(468, 0, r) }
  P(468, 0, x[1])
}
static void c469(void) {
  int s = (int)70000; one = 1;
  double x = (double)-0x123456789ll;
  { double r = (double)((x)++); P(469, 0, r) }
  P(469, 0, x)
}
static void c470(void) {
  float s = (float)2; one = 1;
  unsigned x = (unsigned)90;
  { long long r = (long long)(x -= s * 1); P(470, 0, r) }
  P(470, 0, x)
}
static void c471(void) {
  double s = (double)-5; one = 1;
  double x = (double)100;
  { double r = (double)(x /= s * 1); P(471, 0, r) }
  P(471, 0, x)
}
static void c472(void) {
  long long s = (long long)-1; one = 1;
  unsigned long long y = (unsigned long long)123456789, *x = &y;
  { float r = (float)(*x -= s); P(472, 0, r) }
  P(472, 0, *x)
  P(472, 0, (*x) + 1)
  P(472, 0, sizeof(*x))
}
static void c473(void) {
  unsigned long long s = (unsigned long long)5; one = 1;
  struct { char c; unsigned short f; char e; } x = {1, (unsigned short)100, 2};
  { int r = (int)(x.f *= s * 1); P(473, 0, r) }
  P(473, 0, x.f)
  P(473, 0, x.c + x.e)
}
static void c474(void) {
  _Bool s = (_Bool)3; one = 1;
  struct { char c; unsigned char f; char e; } x = {1, (unsigned char)0x123456789ll, 2};
  { double r = (double)(x.f |= s); P(474, 0, r) }
  P(474, 0, x.f)
  P(474, 0, x.c + x.e)
  P(474, 0, (x.f) + 1)
  P(474, 0, sizeof(x.f))
}
static void c475(void) {
  signed char s = (signed char)0; one = 1;
  struct { int p : 3; int f : 5; unsigned q : 2; } x = {1, (int)7, 1};
  { long long r = (long long)(x.f >>= s); P(475, 0, r) }
  P(475, 0, x.f)
  P(475, 0, x.p + x.q * 10)
}
static void c476(void) {
  signed char s = (signed char)11; one = 1;
  long y[4] = {(long)7, (long)7, (long)7, 1}, *x = y;
  { double r = (double)(*x++ *= s * 1); P(476, 0, r) }
  P(476, 0, y[0])
  P(476, 0, x - y)
  P(476, 0, y[1])
  P(476, 0, (y[0]) + 1)
  P(476, 0, sizeof(y[0]))
}
static void c477(void) {
  signed char s = (signed char)7; one = 1;
  struct { unsigned p : 3; _Bool f : 1; unsigned q : 2; } x = {1, (_Bool)1, 1};
  { float r = (float)(x.f &= s); P(477, 0, r) }
  P(477, 0, x.f)
  P(477, 0, x.p + x.q * 10)
}
static void c478(void) {
  unsigned short s = (unsigned short)-1; one = 1;
  struct { char c; double f; char e; } x = {1, (double)0x123456789ll, 2};
  { double r = (double)((x.f)++); P(478, 0, r) }
  P(478, 0, x.f)
  P(478, 0, x.c + x.e)
}
static void c479(void) {
  double s = (double)0; one = 1;
  struct { char c; float f; char e; } x = {1, (float)-70000, 2};
  { double r = (double)((x.f)++); P(479, 0, r) }
  P(479, 0, x.f)
  P(479, 0, x.c + x.e)
}
static void c480(void) {
  double s = (double)3; one = 1;
  float y = (float)123456789, *z = &y, **x = &z;
  { double r = (double)(**x /= s + one); P(480, 0, r) }
  P(480, 0, **x)
}
static void c481(void) {
  int s = (int)1; one = 1;
  long long y = (long long)3, *z = &y, **x = &z;
  { int r = (int)(**x <<= s); P(481, 0, r) }
  P(481, 0, **x)
}
static void c482(void) {
  double s = (double)1; one = 1;
  struct { unsigned p : 3; unsigned f : 31; unsigned q : 2; } x = {1, (unsigned)20, 1};
  { unsigned char r = (unsigned char)(x.f = s * 1); P(482, 0, r) }
  P(482, 0, x.f)
  P(482, 0, x.p + x.q * 10)
}
static void c483(void) {
  unsigned short s = (unsigned short)127; one = 1;
  struct { short c; struct { char h; unsigned char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned char)30000;
  { float r = (float)((x->n[idx(1)].f[one])++); P(483, 0, r) }
  P(483, 0, y.n[1].f[1])
  P(483, 0, (y.n[1].f[1]) + 1)
  P(483, 0, sizeof(y.n[1].f[1]))
}
static void c484(void) {
  char s = (char)70000; one = 1;
  float y = (float)30000, *x = &y;
  { double r = (double)((*x)++); P(484, 0, r) }
  P(484, 0, *x)
}
static void c485(void) {
  float s = (float)100; one = 1;
  struct { char c; double f; char e; } x = {1, (double)0, 2};
  { double r = (double)(x.f += s * 1); P(485, 0, r) }
  P(485, 0, x.f)
  P(485, 0, x.c + x.e)
}
static void c486(void) {
  float s = (float)2; one = 1;
  struct { char c; long f; char e; } x = {1, (long)20, 2};
  { double r = (double)((x.f)++); P(486, 0, r) }
  P(486, 0, x.f)
  P(486, 0, x.c + x.e)
  P(486, 0, (x.f) + 1)
  P(486, 0, sizeof(x.f))
}
static void c487(void) {
  signed char s = (signed char)-70000; one = 1;
  char y = (char)7, *x = &y;
  { float r = (float)(*x |= s + one); P(487, 0, r) }
  P(487, 0, *x)
}
static void c488(void) {
  char s = (char)100; one = 1;
  float x[3] = {(float)123456789, (float)123456789, (float)123456789};
  { double r = (double)(++x[idx(1)]); P(488, 0, r) }
  P(488, 0, x[1])
}
static void c489(void) {
  unsigned short s = (unsigned short)200; one = 1;
  struct { short c; struct { char h; _Bool f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (_Bool)-100;
  { unsigned r = (unsigned)(x->n[idx(1)].f[one] = s); P(489, 0, r) }
  P(489, 0, y.n[1].f[1])
}
static void c490(void) {
  float s = (float)3; one = 1;
  struct { short p : 3; short f : 9; unsigned q : 2; } x = {1, (short)20, 1};
  { int r = (int)((x.f)--); P(490, 0, r) }
  P(490, 0, x.f)
  P(490, 0, x.p + x.q * 10)
  P(490, 0, ((int)x.f) + 1)
  P(490, 0, sizeof(x))
}
static void c491(void) {
  long long s = (long long)2147483647; one = 1;
  short x[3] = {(short)2147483647, (short)2147483647, (short)2147483647};
  { double r = (double)(x[idx(1)] ^= s); P(491, 0, r) }
  P(491, 0, x[1])
}
static void c492(void) {
  unsigned short s = (unsigned short)-0x123456789ll; one = 1;
  struct { char c; float f; char e; } x = {1, (float)-0x123456789ll, 2};
  { double r = (double)(x.f += s); P(492, 0, r) }
  P(492, 0, x.f)
  P(492, 0, x.c + x.e)
}
static void c493(void) {
  unsigned s = (unsigned)7; one = 1;
  static double x; x = (double)100;
  { double r = (double)(x /= s + one); P(493, 0, r) }
  P(493, 0, x)
}
static void c494(void) {
  unsigned long s = (unsigned long)1; one = 1;
  struct { short c; struct { char h; double f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (double)200;
  { double r = (double)((x->n[idx(1)].f[one])++); P(494, 0, r) }
  P(494, 0, y.n[1].f[1])
}
static void c495(void) {
  unsigned short s = (unsigned short)30000; one = 1;
  unsigned short y[3] = {(unsigned short)7, (unsigned short)7, (unsigned short)7}, *x = y;
  { unsigned char r = (unsigned char)(x[idx(one)] += s); P(495, 0, r) }
  P(495, 0, x[1])
}
static void c496(void) {
  unsigned long s = (unsigned long)1; one = 1;
  struct { unsigned p : 3; unsigned f : 7; unsigned q : 2; } x = {1, (unsigned)30000, 1};
  { unsigned r = (unsigned)((x.f)++); P(496, 0, r) }
  P(496, 0, x.f)
  P(496, 0, x.p + x.q * 10)
}
static void c497(void) {
  double s = (double)2; one = 1;
  struct { int p : 3; int f : 17; unsigned q : 2; } x = {1, (int)5, 1};
  { double r = (double)(x.f += s * 1); P(497, 0, r) }
  P(497, 0, x.f)
  P(497, 0, x.p + x.q * 10)
  P(497, 0, ((int)x.f) + 1)
  P(497, 0, sizeof(x))
}
static void c498(void) {
  long long s = (long long)-100; one = 1;
  long x[3] = {(long)123456789, (long)123456789, (long)123456789};
  { unsigned char r = (unsigned char)(x[idx(1)] = s + one); P(498, 0, r) }
  P(498, 0, x[1])
}
static void c499(void) {
  int s = (int)3; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)1, 1};
  { unsigned char r = (unsigned char)(x.f *= s + one); P(499, 0, r) }
  P(499, 0, x.f)
  P(499, 0, x.p + x.q * 10)
}
static void c500(void) {
  unsigned s = (unsigned)200; one = 1;
  struct { char c; unsigned short f; char e; } x = {1, (unsigned short)0x123456789ll, 2};
  { float r = (float)(--x.f); P(500, 0, r) }
  P(500, 0, x.f)
  P(500, 0, x.c + x.e)
}
static void c501(void) {
  signed char s = (signed char)0; one = 1;
  long long y[3] = {(long long)-100, (long long)-100, (long long)-100}, *x = y;
  { unsigned r = (unsigned)(x[idx(one)] += s); P(501, 0, r) }
  P(501, 0, x[1])
  P(501, 0, (x[1]) + 1)
  P(501, 0, sizeof(x[1]))
}
static void c502(void) {
  short s = (short)100; one = 1;
  long y = (long)7, *x = &y;
  { unsigned r = (unsigned)(*x += s + one); P(502, 0, r) }
  P(502, 0, *x)
}
static void c503(void) {
  unsigned short s = (unsigned short)-70000; one = 1;
  unsigned long long x = (unsigned long long)-100;
  { int r = (int)(x &= s); P(503, 0, r) }
  P(503, 0, x)
}
static void c504(void) {
  short s = (short)70000; one = 1;
  struct { int p : 3; int f : 17; unsigned q : 2; } x = {1, (int)7, 1};
  { unsigned r = (unsigned)(x.f += s); P(504, 0, r) }
  P(504, 0, x.f)
  P(504, 0, x.p + x.q * 10)
}
static void c505(void) {
  float s = (float)1; one = 1;
  unsigned y = (unsigned)20, *z = &y, **x = &z;
  { long long r = (long long)((**x)++); P(505, 0, r) }
  P(505, 0, **x)
  P(505, 0, (**x) + 1)
  P(505, 0, sizeof(**x))
}
static void c506(void) {
  double s = (double)1; one = 1;
  unsigned long x = (unsigned long)5;
  { float r = (float)(x *= s * 1); P(506, 0, r) }
  P(506, 0, x)
}
static void c507(void) {
  float s = (float)30000; one = 1;
  struct { char c; double f; char e; } x = {1, (double)0x123456789ll, 2};
  { double r = (double)(--x.f); P(507, 0, r) }
  P(507, 0, x.f)
  P(507, 0, x.c + x.e)
}
static void c508(void) {
  double s = (double)1; one = 1;
  signed char y[3] = {(signed char)5, (signed char)5, (signed char)5}, *x = y;
  { float r = (float)(--x[idx(one)]); P(508, 0, r) }
  P(508, 0, x[1])
}
static void c509(void) {
  unsigned long s = (unsigned long)2147483647; one = 1;
  struct { unsigned p : 3; _Bool f : 1; unsigned q : 2; } x = {1, (_Bool)123456789, 1};
  { double r = (double)(x.f = s + one); P(509, 0, r) }
  P(509, 0, x.f)
  P(509, 0, x.p + x.q * 10)
  P(509, 0, ((int)x.f) + 1)
  P(509, 0, sizeof(x))
}
static void c510(void) {
  long s = (long)-5; one = 1;
  struct { short c; struct { char h; signed char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (signed char)-129;
  { unsigned r = (unsigned)(x->n[idx(1)].f[one] /= s); P(510, 0, r) }
  P(510, 0, y.n[1].f[1])
}
static void c511(void) {
  double s = (double)3; one = 1;
  int x = (int)5;
  { unsigned r = (unsigned)(++x); P(511, 0, r) }
  P(511, 0, x)
}
static void c512(void) {
  unsigned long s = (unsigned long)2147483647; one = 1;
  signed char x[3] = {(signed char)-1, (signed char)-1, (signed char)-1};
  { double r = (double)(x[idx(1)] |= s * 1); P(512, 0, r) }
  P(512, 0, x[1])
  P(512, 0, (x[1]) + 1)
  P(512, 0, sizeof(x[1]))
}
static void c513(void) {
  float s = (float)2; one = 1;
  static long long x; x = (long long)5;
  { float r = (float)(x += s + one); P(513, 0, r) }
  P(513, 0, x)
  P(513, 0, (x) + 1)
  P(513, 0, sizeof(x))
}
static void c514(void) {
  long s = (long)1; one = 1;
  unsigned long long x[3] = {(unsigned long long)100, (unsigned long long)100, (unsigned long long)100};
  { unsigned char r = (unsigned char)(x[idx(1)] <<= s); P(514, 0, r) }
  P(514, 0, x[1])
}
static void c515(void) {
  long long s = (long long)127; one = 1;
  struct { short p : 3; short f : 9; unsigned q : 2; } x = {1, (short)7, 1};
  { unsigned char r = (unsigned char)(x.f -= s * 1); P(515, 0, r) }
  P(515, 0, x.f)
  P(515, 0, x.p + x.q * 10)
}
static void c516(void) {
  double s = (double)1; one = 1;
  unsigned long long y = (unsigned long long)20, *x = &y;
  { unsigned char r = (unsigned char)(*x /= s + one); P(516, 0, r) }
  P(516, 0, *x)
  P(516, 0, (*x) + 1)
  P(516, 0, sizeof(*x))
}
static void c517(void) {
  int s = (int)200; one = 1;
  struct { char c; char f; char e; } x = {1, (char)-1, 2};
  { int r = (int)(x.f += s); P(517, 0, r) }
  P(517, 0, x.f)
  P(517, 0, x.c + x.e)
}
static void c518(void) {
  float s = (float)3; one = 1;
  short x = (short)1;
  { float r = (float)(++x); P(518, 0, r) }
  P(518, 0, x)
  P(518, 0, (x) + 1)
  P(518, 0, sizeof(x))
}
static void c519(void) {
  long s = (long)1; one = 1;
  struct { short c; struct { char h; short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (short)1;
  { long long r = (long long)(x->n[idx(1)].f[one] <<= s); P(519, 0, r) }
  P(519, 0, y.n[1].f[1])
  P(519, 0, (y.n[1].f[1]) + 1)
  P(519, 0, sizeof(y.n[1].f[1]))
}
static void c520(void) {
  float s = (float)2147483647; one = 1;
  double y[3] = {(double)0, (double)0, (double)0}, *x = y;
  { double r = (double)(x[idx(one)] += s + one); P(520, 0, r) }
  P(520, 0, x[1])
}
static void c521(void) {
  double s = (double)3; one = 1;
  double y[4] = {(double)7, (double)7, (double)7, 1}, *x = y;
  { double r = (double)(*x++ /= s * 1); P(521, 0, r) }
  P(521, 0, y[0])
  P(521, 0, x - y)
  P(521, 0, y[1])
}
static void c522(void) {
  long s = (long)0; one = 1;
  long y[4] = {(long)-70000, (long)-70000, (long)-70000, 1}, *x = y;
  { long long r = (long long)(*x++ |= s * 1); P(522, 0, r) }
  P(522, 0, y[0])
  P(522, 0, x - y)
  P(522, 0, y[1])
}
static void c523(void) {
  signed char s = (signed char)100; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)2147483647, 1};
  { long long r = (long long)(++x.f); P(523, 0, r) }
  P(523, 0, x.f)
  P(523, 0, x.p + x.q * 10)
  P(523, 0, ((int)x.f) + 1)
  P(523, 0, sizeof(x))
}
static void c524(void) {
  signed char s = (signed char)-3; one = 1;
  static unsigned x; x = (unsigned)100;
  { long long r = (long long)(x *= s); P(524, 0, r) }
  P(524, 0, x)
  P(524, 0, (x) + 1)
  P(524, 0, sizeof(x))
}
static void c525(void) {
  short s = (short)30000; one = 1;
  unsigned y[3] = {(unsigned)127, (unsigned)127, (unsigned)127}, *x = y;
  { long long r = (long long)((x[idx(one)])++); P(525, 0, r) }
  P(525, 0, x[1])
}
static void c526(void) {
  unsigned long long s = (unsigned long long)0; one = 1;
  short y[3] = {(short)123456789, (short)123456789, (short)123456789}, *x = y;
  { unsigned r = (unsigned)(--x[idx(one)]); P(526, 0, r) }
  P(526, 0, x[1])
}
static void c527(void) {
  int s = (int)1; one = 1;
  float y = (float)-100, *z = &y, **x = &z;
  { double r = (double)(**x -= s); P(527, 0, r) }
  P(527, 0, **x)
  P(527, 0, (**x) + 1)
  P(527, 0, sizeof(**x))
}
static void c528(void) {
  unsigned long long s = (unsigned long long)30000; one = 1;
  unsigned long y[4] = {(unsigned long)-1, (unsigned long)-1, (unsigned long)-1, 1}, *x = y;
  { long long r = (long long)(*x++ = s * 1); P(528, 0, r) }
  P(528, 0, y[0])
  P(528, 0, x - y)
  P(528, 0, y[1])
}
static void c529(void) {
  double s = (double)3; one = 1;
  struct { int p : 3; int f : 17; unsigned q : 2; } x = {1, (int)5, 1};
  { unsigned char r = (unsigned char)(x.f /= s); P(529, 0, r) }
  P(529, 0, x.f)
  P(529, 0, x.p + x.q * 10)
}
static void c530(void) {
  double s = (double)1; one = 1;
  unsigned long long x = (unsigned long long)5;
  { double r = (double)(x *= s * 1); P(530, 0, r) }
  P(530, 0, x)
}
static void c531(void) {
  float s = (float)3; one = 1;
  long long y = (long long)90, *z = &y, **x = &z;
  { long long r = (long long)(**x -= s + one); P(531, 0, r) }
  P(531, 0, **x)
}
static void c532(void) {
  float s = (float)0x123456789ll; one = 1;
  float y = (float)70000, *z = &y, **x = &z;
  { double r = (double)(**x += s); P(532, 0, r) }
  P(532, 0, **x)
}
static void c533(void) {
  unsigned s = (unsigned)-3; one = 1;
  struct { int p : 3; int f : 5; unsigned q : 2; } x = {1, (int)3, 1};
  { long long r = (long long)(x.f *= s); P(533, 0, r) }
  P(533, 0, x.f)
  P(533, 0, x.p + x.q * 10)
}
static void c534(void) {
  unsigned s = (unsigned)3; one = 1;
  short y = (short)0x123456789ll, *z = &y, **x = &z;
  { float r = (float)(--**x); P(534, 0, r) }
  P(534, 0, **x)
}
static void c535(void) {
  unsigned long long s = (unsigned long long)123456789; one = 1;
  double x[3] = {(double)30000, (double)30000, (double)30000};
  { double r = (double)(x[idx(1)] += s * 1); P(535, 0, r) }
  P(535, 0, x[1])
  P(535, 0, (x[1]) + 1)
  P(535, 0, sizeof(x[1]))
}
static void c536(void) {
  short s = (short)-1; one = 1;
  long long y = (long long)200, *x = &y;
  { float r = (float)(*x += s); P(536, 0, r) }
  P(536, 0, *x)
}
static void c537(void) {
  char s = (char)3; one = 1;
  static unsigned long x; x = (unsigned long)200;
  { long long r = (long long)(x += s); P(537, 0, r) }
  P(537, 0, x)
  P(537, 0, (x) + 1)
  P(537, 0, sizeof(x))
}
static void c538(void) {
  short s = (short)200; one = 1;
  unsigned char y = (unsigned char)1, *x = &y;
  { int r = (int)((*x)--); P(538, 0, r) }
  P(538, 0, *x)
  P(538, 0, (*x) + 1)
  P(538, 0, sizeof(*x))
}
static void c539(void) {
  unsigned long s = (unsigned long)11; one = 1;
  static unsigned char x; x = (unsigned char)7;
  { double r = (double)(x *= s); P(539, 0, r) }
  P(539, 0, x)
}
static void c540(void) {
  int s = (int)7; one = 1;
  unsigned long long y[4] = {(unsigned long long)7, (unsigned long long)7, (unsigned long long)7, 1}, *x = y;
  { double r = (double)(*x++ ^= s); P(540, 0, r) }
  P(540, 0, y[0])
  P(540, 0, x - y)
  P(540, 0, y[1])
}
static void c541(void) {
  long long s = (long long)100; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)30000, 1};
  { float r = (float)((x.f)++); P(541, 0, r) }
  P(541, 0, x.f)
  P(541, 0, x.p + x.q * 10)
}
static void c542(void) {
  _Bool s = (_Bool)200; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)200, 1};
  { unsigned r = (unsigned)(--x.f); P(542, 0, r) }
  P(542, 0, x.f)
  P(542, 0, x.p + x.q * 10)
  P(542, 0, ((int)x.f) + 1)
  P(542, 0, sizeof(x))
}
static void c543(void) {
  unsigned long long s = (unsigned long long)0; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)127, 1};
  { float r = (float)(x.f >>= s); P(543, 0, r) }
  P(543, 0, x.f)
  P(543, 0, x.p + x.q * 10)
}
static void c544(void) {
  float s = (float)-0x123456789ll; one = 1;
  struct { char c; double f; char e; } x = {1, (double)127, 2};
  { double r = (double)(x.f -= s); P(544, 0, r) }
  P(544, 0, x.f)
  P(544, 0, x.c + x.e)
  P(544, 0, (x.f) + 1)
  P(544, 0, sizeof(x.f))
}
static void c545(void) {
  long long s = (long long)30000; one = 1;
  unsigned long y = (unsigned long)0, *x = &y;
  { unsigned char r = (unsigned char)(*x ^= s + one); P(545, 0, r) }
  P(545, 0, *x)
  P(545, 0, (*x) + 1)
  P(545, 0, sizeof(*x))
}
static void c546(void) {
  int s = (int)3; one = 1;
  struct { unsigned p : 3; unsigned f : 7; unsigned q : 2; } x = {1, (unsigned)-1, 1};
  { unsigned char r = (unsigned char)(x.f ^= s * 1); P(546, 0, r) }
  P(546, 0, x.f)
  P(546, 0, x.p + x.q * 10)
}
static void c547(void) {
  char s = (char)100; one = 1;
  struct { char c; double f; char e; } x = {1, (double)0x123456789ll, 2};
  { double r = (double)((x.f)++); P(547, 0, r) }
  P(547, 0, x.f)
  P(547, 0, x.c + x.e)
  P(547, 0, (x.f) + 1)
  P(547, 0, sizeof(x.f))
}
static void c548(void) {
  _Bool s = (_Bool)5; one = 1;
  struct { short c; struct { char h; long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (long)100;
  { double r = (double)(x->n[idx(1)].f[one] *= s + one); P(548, 0, r) }
  P(548, 0, y.n[1].f[1])
}
static void c549(void) {
  long s = (long)2147483647; one = 1;
  struct { short c; struct { char h; _Bool f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (_Bool)-70000;
  { double r = (double)(x->n[idx(1)].f[one] += s * 1); P(549, 0, r) }
  P(549, 0, y.n[1].f[1])
}
static void c550(void) {
  unsigned long long s = (unsigned long long)-0x123456789ll; one = 1;
  long y[3] = {(long)-100, (long)-100, (long)-100}, *x = y;
  { double r = (double)(x[idx(one)] ^= s * 1); P(550, 0, r) }
  P(550, 0, x[1])
}
static void c551(void) {
  short s = (short)-129; one = 1;
  short y = (short)1, *x = &y;
  { float r = (float)(*x += s); P(551, 0, r) }
  P(551, 0, *x)
}
static void c552(void) {
  short s = (short)100; one = 1;
  struct { short c; struct { char h; unsigned long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned long)-70000;
  { unsigned char r = (unsigned char)(x->n[idx(1)].f[one] /= s); P(552, 0, r) }
  P(552, 0, y.n[1].f[1])
  P(552, 0, (y.n[1].f[1]) + 1)
  P(552, 0, sizeof(y.n[1].f[1]))
}
static void c553(void) {
  unsigned s = (unsigned)-3; one = 1;
  signed char y[3] = {(signed char)3, (signed char)3, (signed char)3}, *x = y;
  { int r = (int)(x[idx(one)] *= s + one); P(553, 0, r) }
  P(553, 0, x[1])
}
static void c554(void) {
  long s = (long)127; one = 1;
  unsigned long long y[4] = {(unsigned long long)-70000, (unsigned long long)-70000, (unsigned long long)-70000, 1}, *x = y;
  { float r = (float)(++(*x++)); P(554, 0, r) }
  P(554, 0, y[0])
  P(554, 0, x - y)
  P(554, 0, y[1])
}
static void c555(void) {
  long long s = (long long)2147483647; one = 1;
  double x = (double)30000;
  { double r = (double)((x)++); P(555, 0, r) }
  P(555, 0, x)
}
static void c556(void) {
  double s = (double)2; one = 1;
  unsigned short y[3] = {(unsigned short)1, (unsigned short)1, (unsigned short)1}, *x = y;
  { unsigned char r = (unsigned char)(++x[idx(one)]); P(556, 0, r) }
  P(556, 0, x[1])
}
static void c557(void) {
  double s = (double)3; one = 1;
  struct { short c; struct { char h; short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (short)90;
  { long long r = (long long)(x->n[idx(1)].f[one] -= s * 1); P(557, 0, r) }
  P(557, 0, y.n[1].f[1])
}
static void c558(void) {
  short s = (short)2; one = 1;
  struct { short c; struct { char h; unsigned short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned short)3;
  { float r = (float)(x->n[idx(1)].f[one] <<= s); P(558, 0, r) }
  P(558, 0, y.n[1].f[1])
  P(558, 0, (y.n[1].f[1]) + 1)
  P(558, 0, sizeof(y.n[1].f[1]))
}
static void c559(void) {
  double s = (double)3; one = 1;
  long x = (long)20;
  { int r = (int)((x)--); P(559, 0, r) }
  P(559, 0, x)
}
static void c560(void) {
  double s = (double)3; one = 1;
  struct { char c; double f; char e; } x = {1, (double)70000, 2};
  { double r = (double)(--x.f); P(560, 0, r) }
  P(560, 0, x.f)
  P(560, 0, x.c + x.e)
}
static void c561(void) {
  char s = (char)1; one = 1;
  struct { short c; struct { char h; char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (char)-129;
  { unsigned char r = (unsigned char)(x->n[idx(1)].f[one] |= s); P(561, 0, r) }
  P(561, 0, y.n[1].f[1])
}
static void c562(void) {
  unsigned long s = (unsigned long)-3; one = 1;
  signed char x[3] = {(signed char)7, (signed char)7, (signed char)7};
  { long long r = (long long)(x[idx(1)] *= s); P(562, 0, r) }
  P(562, 0, x[1])
}
static void c563(void) {
  double s = (double)1; one = 1;
  long long y[3] = {(long long)90, (long long)90, (long long)90}, *x = y;
  { unsigned r = (unsigned)(x[idx(one)] -= s); P(563, 0, r) }
  P(563, 0, x[1])
}
static void c564(void) {
  double s = (double)-100; one = 1;
  float x[3] = {(float)1, (float)1, (float)1};
  { double r = (double)(x[idx(1)] += s + one); P(564, 0, r) }
  P(564, 0, x[1])
}
static void c565(void) {
  long s = (long)30000; one = 1;
  _Bool y = (_Bool)7, *x = &y;
  { double r = (double)(*x |= s); P(565, 0, r) }
  P(565, 0, *x)
}
static void c566(void) {
  long s = (long)100; one = 1;
  struct { short p : 3; short f : 9; unsigned q : 2; } x = {1, (short)-100, 1};
  { unsigned char r = (unsigned char)(x.f += s * 1); P(566, 0, r) }
  P(566, 0, x.f)
  P(566, 0, x.p + x.q * 10)
  P(566, 0, ((int)x.f) + 1)
  P(566, 0, sizeof(x))
}
static void c567(void) {
  unsigned long long s = (unsigned long long)127; one = 1;
  unsigned char y[3] = {(unsigned char)127, (unsigned char)127, (unsigned char)127}, *x = y;
  { float r = (float)(x[idx(one)] |= s); P(567, 0, r) }
  P(567, 0, x[1])
}
static void c568(void) {
  short s = (short)-0x123456789ll; one = 1;
  struct { short c; struct { char h; unsigned char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned char)0x123456789ll;
  { long long r = (long long)((x->n[idx(1)].f[one])--); P(568, 0, r) }
  P(568, 0, y.n[1].f[1])
  P(568, 0, (y.n[1].f[1]) + 1)
  P(568, 0, sizeof(y.n[1].f[1]))
}
static void c569(void) {
  long long s = (long long)70000; one = 1;
  struct { char c; float f; char e; } x = {1, (float)200, 2};
  { double r = (double)(x.f += s + one); P(569, 0, r) }
  P(569, 0, x.f)
  P(569, 0, x.c + x.e)
}
static void c570(void) {
  long long s = (long long)2147483647; one = 1;
  float y[3] = {(float)7, (float)7, (float)7}, *x = y;
  { double r = (double)(--x[idx(one)]); P(570, 0, r) }
  P(570, 0, x[1])
  P(570, 0, (x[1]) + 1)
  P(570, 0, sizeof(x[1]))
}
static void c571(void) {
  long long s = (long long)0; one = 1;
  struct { char c; signed char f; char e; } x = {1, (signed char)0, 2};
  { long long r = (long long)(x.f >>= s); P(571, 0, r) }
  P(571, 0, x.f)
  P(571, 0, x.c + x.e)
}
static void c572(void) {
  long s = (long)123456789; one = 1;
  struct { unsigned p : 3; unsigned f : 31; unsigned q : 2; } x = {1, (unsigned)-100, 1};
  { unsigned r = (unsigned)(x.f = s + one); P(572, 0, r) }
  P(572, 0, x.f)
  P(572, 0, x.p + x.q * 10)
  P(572, 0, ((int)x.f) + 1)
  P(572, 0, sizeof(x))
}
static void c573(void) {
  float s = (float)2; one = 1;
  struct { short c; struct { char h; int f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (int)20;
  { unsigned r = (unsigned)(x->n[idx(1)].f[one] = s * 1); P(573, 0, r) }
  P(573, 0, y.n[1].f[1])
}
static void c574(void) {
  signed char s = (signed char)-70000; one = 1;
  struct { int p : 3; int f : 5; unsigned q : 2; } x = {1, (int)-0x123456789ll, 1};
  { int r = (int)(x.f ^= s); P(574, 0, r) }
  P(574, 0, x.f)
  P(574, 0, x.p + x.q * 10)
}
static void c575(void) {
  unsigned long s = (unsigned long)3; one = 1;
  unsigned long x = (unsigned long)-100;
  { unsigned r = (unsigned)(x &= s); P(575, 0, r) }
  P(575, 0, x)
  P(575, 0, (x) + 1)
  P(575, 0, sizeof(x))
}
static void c576(void) {
  float s = (float)3; one = 1;
  _Bool y = (_Bool)90, *x = &y;
  { unsigned char r = (unsigned char)(*x -= s * 1); P(576, 0, r) }
  P(576, 0, *x)
}
static void c577(void) {
  short s = (short)123456789; one = 1;
  unsigned long y = (unsigned long)123456789, *z = &y, **x = &z;
  { double r = (double)(**x -= s); P(577, 0, r) }
  P(577, 0, **x)
}
static void c578(void) {
  char s = (char)-70000; one = 1;
  struct { int p : 3; int f : 5; unsigned q : 2; } x = {1, (int)70000, 1};
  { unsigned char r = (unsigned char)(x.f = s + one); P(578, 0, r) }
  P(578, 0, x.f)
  P(578, 0, x.p + x.q * 10)
}
static void c579(void) {
  long s = (long)-100; one = 1;
  int x[3] = {(int)1, (int)1, (int)1};
  { long long r = (long long)(x[idx(1)] |= s + one); P(579, 0, r) }
  P(579, 0, x[1])
}
static void c580(void) {
  char s = (char)-129; one = 1;
  unsigned char x = (unsigned char)2147483647;
  { long long r = (long long)(--x); P(580, 0, r) }
  P(580, 0, x)
}
static void c581(void) {
  unsigned char s = (unsigned char)-100; one = 1;
  static double x; x = (double)0x123456789ll;
  { double r = (double)(++x); P(581, 0, r) }
  P(581, 0, x)
}
static void c582(void) {
  char s = (char)-100; one = 1;
  float y = (float)-100, *z = &y, **x = &z;
  { double r = (double)((**x)++); P(582, 0, r) }
  P(582, 0, **x)
}
static void c583(void) {
  signed char s = (signed char)-129; one = 1;
  struct { short c; struct { char h; _Bool f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (_Bool)-0x123456789ll;
  { unsigned char r = (unsigned char)(x->n[idx(1)].f[one] ^= s); P(583, 0, r) }
  P(583, 0, y.n[1].f[1])
  P(583, 0, (y.n[1].f[1]) + 1)
  P(583, 0, sizeof(y.n[1].f[1]))
}
static void c584(void) {
  double s = (double)1; one = 1;
  int y[3] = {(int)5, (int)5, (int)5}, *x = y;
  { unsigned char r = (unsigned char)((x[idx(one)])++); P(584, 0, r) }
  P(584, 0, x[1])
}
static void c585(void) {
  double s = (double)3; one = 1;
  int y = (int)20, *x = &y;
  { long long r = (long long)(--*x); P(585, 0, r) }
  P(585, 0, *x)
}
static void c586(void) {
  char s = (char)7; one = 1;
  unsigned short x[3] = {(unsigned short)2147483647, (unsigned short)2147483647, (unsigned short)2147483647};
  { unsigned r = (unsigned)(x[idx(1)] /= s + one); P(586, 0, r) }
  P(586, 0, x[1])
}
static void c587(void) {
  signed char s = (signed char)1; one = 1;
  struct { unsigned p : 3; unsigned f : 31; unsigned q : 2; } x = {1, (unsigned)200, 1};
  { unsigned r = (unsigned)(x.f -= s); P(587, 0, r) }
  P(587, 0, x.f)
  P(587, 0, x.p + x.q * 10)
}
static void c588(void) {
  unsigned short s = (unsigned short)-0x123456789ll; one = 1;
  struct { char c; short f; char e; } x = {1, (short)1, 2};
  { unsigned char r = (unsigned char)(x.f += s); P(588, 0, r) }
  P(588, 0, x.f)
  P(588, 0, x.c + x.e)
}
static void c589(void) {
  unsigned short s = (unsigned short)30000; one = 1;
  struct { short c; struct { char h; float f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (float)3;
  { double r = (double)((x->n[idx(1)].f[one])++); P(589, 0, r) }
  P(589, 0, y.n[1].f[1])
  P(589, 0, (y.n[1].f[1]) + 1)
  P(589, 0, sizeof(y.n[1].f[1]))
}
static void c590(void) {
  unsigned s = (unsigned)30000; one = 1;
  unsigned long long x = (unsigned long long)123456789;
  { unsigned char r = (unsigned char)(x ^= s); P(590, 0, r) }
  P(590, 0, x)
}
static void c591(void) {
  char s = (char)200; one = 1;
  short y = (short)30000, *z = &y, **x = &z;
  { unsigned char r = (unsigned char)(**x -= s); P(591, 0, r) }
  P(591, 0, **x)
  P(591, 0, (**x) + 1)
  P(591, 0, sizeof(**x))
}
static void c592(void) {
  long long s = (long long)2147483647; one = 1;
  double x = (double)100;
  { double r = (double)((x)--); P(592, 0, r) }
  P(592, 0, x)
}
static void c593(void) {
  unsigned long long s = (unsigned long long)-1; one = 1;
  signed char y[4] = {(signed char)-70000, (signed char)-70000, (signed char)-70000, 1}, *x = y;
  { long long r = (long long)(*x++ ^= s); P(593, 0, r) }
  P(593, 0, y[0])
  P(593, 0, x - y)
  P(593, 0, y[1])
}
static void c594(void) {
  unsigned char s = (unsigned char)30000; one = 1;
  struct { short c; struct { char h; long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (long)-70000;
  { long long r = (long long)(x->n[idx(1)].f[one] -= s); P(594, 0, r) }
  P(594, 0, y.n[1].f[1])
}
static void c595(void) {
  char s = (char)2147483647; one = 1;
  struct { short p : 3; short f : 9; unsigned q : 2; } x = {1, (short)-129, 1};
  { unsigned r = (unsigned)(x.f += s + one); P(595, 0, r) }
  P(595, 0, x.f)
  P(595, 0, x.p + x.q * 10)
  P(595, 0, ((int)x.f) + 1)
  P(595, 0, sizeof(x))
}
static void c596(void) {
  double s = (double)2; one = 1;
  unsigned long long x = (unsigned long long)1;
  { double r = (double)(x = s); P(596, 0, r) }
  P(596, 0, x)
}
static void c597(void) {
  _Bool s = (_Bool)-70000; one = 1;
  struct { short c; struct { char h; long long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (long long)100;
  { unsigned r = (unsigned)((x->n[idx(1)].f[one])++); P(597, 0, r) }
  P(597, 0, y.n[1].f[1])
}
static void c598(void) {
  float s = (float)2; one = 1;
  unsigned char y = (unsigned char)20, *z = &y, **x = &z;
  { float r = (float)(**x += s * 1); P(598, 0, r) }
  P(598, 0, **x)
}
static void c599(void) {
  unsigned s = (unsigned)-129; one = 1;
  struct { char c; double f; char e; } x = {1, (double)7, 2};
  { double r = (double)((x.f)--); P(599, 0, r) }
  P(599, 0, x.f)
  P(599, 0, x.c + x.e)
  P(599, 0, (x.f) + 1)
  P(599, 0, sizeof(x.f))
}
static void c600(void) {
  unsigned char s = (unsigned char)3; one = 1;
  struct { short c; struct { char h; unsigned char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned char)-1;
  { unsigned char r = (unsigned char)(x->n[idx(1)].f[one] %= s); P(600, 0, r) }
  P(600, 0, y.n[1].f[1])
}
static void c601(void) {
  unsigned long s = (unsigned long)2147483647; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)-0x123456789ll, 1};
  { long long r = (long long)(x.f += s); P(601, 0, r) }
  P(601, 0, x.f)
  P(601, 0, x.p + x.q * 10)
  P(601, 0, ((int)x.f) + 1)
  P(601, 0, sizeof(x))
}
static void c602(void) {
  int s = (int)123456789; one = 1;
  unsigned short x = (unsigned short)123456789;
  { long long r = (long long)(--x); P(602, 0, r) }
  P(602, 0, x)
  P(602, 0, (x) + 1)
  P(602, 0, sizeof(x))
}
static void c603(void) {
  double s = (double)1; one = 1;
  short y[3] = {(short)1, (short)1, (short)1}, *x = y;
  { int r = (int)(x[idx(one)] *= s); P(603, 0, r) }
  P(603, 0, x[1])
}
static void c604(void) {
  long s = (long)127; one = 1;
  static long long x; x = (long long)0;
  { unsigned r = (unsigned)(--x); P(604, 0, r) }
  P(604, 0, x)
  P(604, 0, (x) + 1)
  P(604, 0, sizeof(x))
}
static void c605(void) {
  signed char s = (signed char)100; one = 1;
  float y = (float)1, *z = &y, **x = &z;
  { double r = (double)(**x += s); P(605, 0, r) }
  P(605, 0, **x)
}
static void c606(void) {
  unsigned s = (unsigned)3; one = 1;
  struct { short p : 3; short f : 9; unsigned q : 2; } x = {1, (short)127, 1};
  { double r = (double)(x.f /= s * 1); P(606, 0, r) }
  P(606, 0, x.f)
  P(606, 0, x.p + x.q * 10)
  P(606, 0, ((int)x.f) + 1)
  P(606, 0, sizeof(x))
}
static void c607(void) {
  unsigned char s = (unsigned char)2; one = 1;
  static signed char x; x = (signed char)1;
  { double r = (double)(x <<= s); P(607, 0, r) }
  P(607, 0, x)
}
static void c608(void) {
  int s = (int)-1; one = 1;
  struct { unsigned p : 3; _Bool f : 1; unsigned q : 2; } x = {1, (_Bool)200, 1};
  { unsigned char r = (unsigned char)(x.f = s); P(608, 0, r) }
  P(608, 0, x.f)
  P(608, 0, x.p + x.q * 10)
  P(608, 0, ((int)x.f) + 1)
  P(608, 0, sizeof(x))
}
static void c609(void) {
  unsigned long s = (unsigned long)-0x123456789ll; one = 1;
  unsigned long y = (unsigned long)-1, *z = &y, **x = &z;
  { long long r = (long long)(**x ^= s); P(609, 0, r) }
  P(609, 0, **x)
  P(609, 0, (**x) + 1)
  P(609, 0, sizeof(**x))
}
static void c610(void) {
  unsigned long s = (unsigned long)7; one = 1;
  static signed char x; x = (signed char)70000;
  { int r = (int)(x /= s * 1); P(610, 0, r) }
  P(610, 0, x)
  P(610, 0, (x) + 1)
  P(610, 0, sizeof(x))
}
static void c611(void) {
  char s = (char)100; one = 1;
  static long x; x = (long)-1;
  { long long r = (long long)(x /= s + one); P(611, 0, r) }
  P(611, 0, x)
}
static void c612(void) {
  double s = (double)1; one = 1;
  unsigned x = (unsigned)20;
  { double r = (double)(x = s + one); P(612, 0, r) }
  P(612, 0, x)
  P(612, 0, (x) + 1)
  P(612, 0, sizeof(x))
}
static void c613(void) {
  _Bool s = (_Bool)1; one = 1;
  static unsigned short x; x = (unsigned short)1;
  { float r = (float)(x <<= s); P(613, 0, r) }
  P(613, 0, x)
}
static void c614(void) {
  unsigned s = (unsigned)-100; one = 1;
  unsigned char x[3] = {(unsigned char)-70000, (unsigned char)-70000, (unsigned char)-70000};
  { unsigned char r = (unsigned char)(x[idx(1)] &= s); P(614, 0, r) }
  P(614, 0, x[1])
  P(614, 0, (x[1]) + 1)
  P(614, 0, sizeof(x[1]))
}
static void c615(void) {
  unsigned s = (unsigned)3; one = 1;
  struct { char c; int f; char e; } x = {1, (int)127, 2};
  { int r = (int)(x.f ^= s + one); P(615, 0, r) }
  P(615, 0, x.f)
  P(615, 0, x.c + x.e)
}
static void c616(void) {
  unsigned s = (unsigned)5; one = 1;
  unsigned long long x = (unsigned long long)100;
  { float r = (float)(x *= s * 1); P(616, 0, r) }
  P(616, 0, x)
  P(616, 0, (x) + 1)
  P(616, 0, sizeof(x))
}
static void c617(void) {
  long long s = (long long)7; one = 1;
  static int x; x = (int)100;
  { unsigned r = (unsigned)(x = s + one); P(617, 0, r) }
  P(617, 0, x)
  P(617, 0, (x) + 1)
  P(617, 0, sizeof(x))
}
static void c618(void) {
  double s = (double)1; one = 1;
  long y = (long)5, *z = &y, **x = &z;
  { unsigned char r = (unsigned char)((**x)--); P(618, 0, r) }
  P(618, 0, **x)
}
static void c619(void) {
  long long s = (long long)3; one = 1;
  float y[3] = {(float)-1, (float)-1, (float)-1}, *x = y;
  { double r = (double)(x[idx(one)] = s * 1); P(619, 0, r) }
  P(619, 0, x[1])
}
static void c620(void) {
  float s = (float)3; one = 1;
  struct { short c; struct { char h; short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (short)5;
  { long long r = (long long)((x->n[idx(1)].f[one])--); P(620, 0, r) }
  P(620, 0, y.n[1].f[1])
}
static void c621(void) {
  unsigned long s = (unsigned long)-1; one = 1;
  struct { short c; struct { char h; float f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (float)-0x123456789ll;
  { double r = (double)((x->n[idx(1)].f[one])++); P(621, 0, r) }
  P(621, 0, y.n[1].f[1])
}
static void c622(void) {
  unsigned long long s = (unsigned long long)127; one = 1;
  struct { char c; double f; char e; } x = {1, (double)127, 2};
  { double r = (double)(x.f = s + one); P(622, 0, r) }
  P(622, 0, x.f)
  P(622, 0, x.c + x.e)
}
static void c623(void) {
  char s = (char)0; one = 1;
  float x = (float)70000;
  { double r = (double)((x)--); P(623, 0, r) }
  P(623, 0, x)
  P(623, 0, (x) + 1)
  P(623, 0, sizeof(x))
}
static void c624(void) {
  long s = (long)1; one = 1;
  struct { short c; struct { char h; unsigned long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned long)200;
  { long long r = (long long)(x->n[idx(1)].f[one] -= s); P(624, 0, r) }
  P(624, 0, y.n[1].f[1])
  P(624, 0, (y.n[1].f[1]) + 1)
  P(624, 0, sizeof(y.n[1].f[1]))
}
static void c625(void) {
  unsigned long long s = (unsigned long long)1; one = 1;
  long long y = (long long)100, *x = &y;
  { long long r = (long long)(*x = s); P(625, 0, r) }
  P(625, 0, *x)
}
static void c626(void) {
  double s = (double)2; one = 1;
  unsigned char x[3] = {(unsigned char)1, (unsigned char)1, (unsigned char)1};
  { int r = (int)(x[idx(1)] = s); P(626, 0, r) }
  P(626, 0, x[1])
}
static void c627(void) {
  unsigned char s = (unsigned char)0; one = 1;
  char y = (char)100, *x = &y;
  { float r = (float)(*x |= s * 1); P(627, 0, r) }
  P(627, 0, *x)
}
static void c628(void) {
  unsigned s = (unsigned)100; one = 1;
  unsigned long y[4] = {(unsigned long)-0x123456789ll, (unsigned long)-0x123456789ll, (unsigned long)-0x123456789ll, 1}, *x = y;
  { unsigned char r = (unsigned char)(*x++ %= s); P(628, 0, r) }
  P(628, 0, y[0])
  P(628, 0, x - y)
  P(628, 0, y[1])
}
static void c629(void) {
  unsigned char s = (unsigned char)-100; one = 1;
  struct { char c; unsigned char f; char e; } x = {1, (unsigned char)30000, 2};
  { float r = (float)(x.f -= s); P(629, 0, r) }
  P(629, 0, x.f)
  P(629, 0, x.c + x.e)
}
static void c630(void) {
  long s = (long)-5; one = 1;
  unsigned long long x = (unsigned long long)1;
  { double r = (double)(x /= s); P(630, 0, r) }
  P(630, 0, x)
}
static void c631(void) {
  _Bool s = (_Bool)0x123456789ll; one = 1;
  double y[3] = {(double)2147483647, (double)2147483647, (double)2147483647}, *x = y;
  { double r = (double)(x[idx(one)] = s); P(631, 0, r) }
  P(631, 0, x[1])
}
static void c632(void) {
  short s = (short)5; one = 1;
  struct { short c; struct { char h; unsigned short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned short)3;
  { double r = (double)(x->n[idx(1)].f[one] *= s * 1); P(632, 0, r) }
  P(632, 0, y.n[1].f[1])
}
static void c633(void) {
  int s = (int)1; one = 1;
  struct { int p : 3; int f : 5; unsigned q : 2; } x = {1, (int)1, 1};
  { unsigned char r = (unsigned char)(x.f = s + one); P(633, 0, r) }
  P(633, 0, x.f)
  P(633, 0, x.p + x.q * 10)
}
static void c634(void) {
  unsigned short s = (unsigned short)-70000; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)-1, 1};
  { float r = (float)(x.f |= s); P(634, 0, r) }
  P(634, 0, x.f)
  P(634, 0, x.p + x.q * 10)
}
static void c635(void) {
  unsigned short s = (unsigned short)70000; one = 1;
  long long y = (long long)70000, *x = &y;
  { long long r = (long long)(*x += s + one); P(635, 0, r) }
  P(635, 0, *x)
}
static void c636(void) {
  unsigned long s = (unsigned long)1; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)3, 1};
  { double r = (double)((x.f)++); P(636, 0, r) }
  P(636, 0, x.f)
  P(636, 0, x.p + x.q * 10)
}
static void c637(void) {
  unsigned char s = (unsigned char)2147483647; one = 1;
  unsigned short y = (unsigned short)7, *x = &y;
  { int r = (int)(*x |= s); P(637, 0, r) }
  P(637, 0, *x)
  P(637, 0, (*x) + 1)
  P(637, 0, sizeof(*x))
}
static void c638(void) {
  long long s = (long long)-100; one = 1;
  unsigned short x = (unsigned short)-100;
  { float r = (float)(x &= s); P(638, 0, r) }
  P(638, 0, x)
  P(638, 0, (x) + 1)
  P(638, 0, sizeof(x))
}
static void c639(void) {
  double s = (double)3; one = 1;
  struct { short c; struct { char h; long long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (long long)5;
  { int r = (int)((x->n[idx(1)].f[one])--); P(639, 0, r) }
  P(639, 0, y.n[1].f[1])
}
static void c640(void) {
  double s = (double)70000; one = 1;
  double x[3] = {(double)0x123456789ll, (double)0x123456789ll, (double)0x123456789ll};
  { double r = (double)((x[idx(1)])++); P(640, 0, r) }
  P(640, 0, x[1])
}
static void c641(void) {
  char s = (char)7; one = 1;
  unsigned char x = (unsigned char)-70000;
  { long long r = (long long)(++x); P(641, 0, r) }
  P(641, 0, x)
}
static void c642(void) {
  long s = (long)-5; one = 1;
  static long long x; x = (long long)2147483647;
  { long long r = (long long)(x %= s); P(642, 0, r) }
  P(642, 0, x)
}
static void c643(void) {
  float s = (float)1; one = 1;
  unsigned long long y = (unsigned long long)1, *x = &y;
  { unsigned char r = (unsigned char)(++*x); P(643, 0, r) }
  P(643, 0, *x)
  P(643, 0, (*x) + 1)
  P(643, 0, sizeof(*x))
}
static void c644(void) {
  unsigned char s = (unsigned char)0x123456789ll; one = 1;
  unsigned char x = (unsigned char)-1;
  { unsigned char r = (unsigned char)(++x); P(644, 0, r) }
  P(644, 0, x)
}
static void c645(void) {
  short s = (short)123456789; one = 1;
  char x = (char)-129;
  { float r = (float)(x -= s + one); P(645, 0, r) }
  P(645, 0, x)
}
static void c646(void) {
  short s = (short)0; one = 1;
  struct { char c; unsigned short f; char e; } x = {1, (unsigned short)7, 2};
  { unsigned char r = (unsigned char)(x.f ^= s); P(646, 0, r) }
  P(646, 0, x.f)
  P(646, 0, x.c + x.e)
}
static void c647(void) {
  long long s = (long long)1; one = 1;
  static short x; x = (short)1;
  { double r = (double)(x <<= s); P(647, 0, r) }
  P(647, 0, x)
}
static void c648(void) {
  unsigned long long s = (unsigned long long)100; one = 1;
  unsigned char y = (unsigned char)2147483647, *z = &y, **x = &z;
  { unsigned char r = (unsigned char)(**x /= s); P(648, 0, r) }
  P(648, 0, **x)
  P(648, 0, (**x) + 1)
  P(648, 0, sizeof(**x))
}
static void c649(void) {
  int s = (int)30000; one = 1;
  struct { unsigned p : 3; _Bool f : 1; unsigned q : 2; } x = {1, (_Bool)-1, 1};
  { float r = (float)(x.f |= s); P(649, 0, r) }
  P(649, 0, x.f)
  P(649, 0, x.p + x.q * 10)
}
static void c650(void) {
  unsigned long s = (unsigned long)3; one = 1;
  unsigned short x = (unsigned short)2147483647;
  { unsigned r = (unsigned)(x -= s + one); P(650, 0, r) }
  P(650, 0, x)
}
static void c651(void) {
  double s = (double)3; one = 1;
  unsigned long y = (unsigned long)1, *z = &y, **x = &z;
  { float r = (float)(**x = s); P(651, 0, r) }
  P(651, 0, **x)
}
static void c652(void) {
  double s = (double)3; one = 1;
  char x[3] = {(char)1, (char)1, (char)1};
  { unsigned r = (unsigned)(--x[idx(1)]); P(652, 0, r) }
  P(652, 0, x[1])
  P(652, 0, (x[1]) + 1)
  P(652, 0, sizeof(x[1]))
}
static void c653(void) {
  float s = (float)1; one = 1;
  char y[3] = {(char)90, (char)90, (char)90}, *x = y;
  { unsigned r = (unsigned)(x[idx(one)] -= s + one); P(653, 0, r) }
  P(653, 0, x[1])
  P(653, 0, (x[1]) + 1)
  P(653, 0, sizeof(x[1]))
}
static void c654(void) {
  float s = (float)2; one = 1;
  int y[3] = {(int)1, (int)1, (int)1}, *x = y;
  { float r = (float)((x[idx(one)])++); P(654, 0, r) }
  P(654, 0, x[1])
}
static void c655(void) {
  int s = (int)2147483647; one = 1;
  long long x = (long long)0x123456789ll;
  { float r = (float)((x)++); P(655, 0, r) }
  P(655, 0, x)
}
static void c656(void) {
  double s = (double)2; one = 1;
  unsigned y[3] = {(unsigned)20, (unsigned)20, (unsigned)20}, *x = y;
  { float r = (float)((x[idx(one)])--); P(656, 0, r) }
  P(656, 0, x[1])
}
static void c657(void) {
  unsigned char s = (unsigned char)-70000; one = 1;
  signed char y = (signed char)2147483647, *x = &y;
  { float r = (float)(*x |= s * 1); P(657, 0, r) }
  P(657, 0, *x)
  P(657, 0, (*x) + 1)
  P(657, 0, sizeof(*x))
}
static void c658(void) {
  unsigned short s = (unsigned short)2147483647; one = 1;
  double y = (double)200, *z = &y, **x = &z;
  { double r = (double)(--**x); P(658, 0, r) }
  P(658, 0, **x)
}
static void c659(void) {
  _Bool s = (_Bool)200; one = 1;
  struct { char c; float f; char e; } x = {1, (float)70000, 2};
  { double r = (double)(x.f -= s * 1); P(659, 0, r) }
  P(659, 0, x.f)
  P(659, 0, x.c + x.e)
}
static void c660(void) {
  long long s = (long long)30000; one = 1;
  double x[3] = {(double)0x123456789ll, (double)0x123456789ll, (double)0x123456789ll};
  { double r = (double)(x[idx(1)] += s); P(660, 0, r) }
  P(660, 0, x[1])
}
static void c661(void) {
  unsigned short s = (unsigned short)1; one = 1;
  struct { int p : 3; int f : 5; unsigned q : 2; } x = {1, (int)30000, 1};
  { double r = (double)(--x.f); P(661, 0, r) }
  P(661, 0, x.f)
  P(661, 0, x.p + x.q * 10)
}
static void c662(void) {
  _Bool s = (_Bool)-3; one = 1;
  struct { char c; int f; char e; } x = {1, (int)7, 2};
  { long long r = (long long)(x.f *= s); P(662, 0, r) }
  P(662, 0, x.f)
  P(662, 0, x.c + x.e)
}
static void c663(void) {
  char s = (char)100; one = 1;
  unsigned y = (unsigned)-100, *x = &y;
  { unsigned char r = (unsigned char)((*x)++); P(663, 0, r) }
  P(663, 0, *x)
}
static void c664(void) {
  unsigned long s = (unsigned long)30000; one = 1;
  short y[3] = {(short)-129, (short)-129, (short)-129}, *x = y;
  { unsigned r = (unsigned)(--x[idx(one)]); P(664, 0, r) }
  P(664, 0, x[1])
}
static void c665(void) {
  int s = (int)100; one = 1;
  struct { char c; long long f; char e; } x = {1, (long long)-100, 2};
  { long long r = (long long)(x.f += s); P(665, 0, r) }
  P(665, 0, x.f)
  P(665, 0, x.c + x.e)
  P(665, 0, (x.f) + 1)
  P(665, 0, sizeof(x.f))
}
static void c666(void) {
  _Bool s = (_Bool)2147483647; one = 1;
  struct { int p : 3; int f : 17; unsigned q : 2; } x = {1, (int)7, 1};
  { float r = (float)((x.f)++); P(666, 0, r) }
  P(666, 0, x.f)
  P(666, 0, x.p + x.q * 10)
}
static void c667(void) {
  unsigned s = (unsigned)-0x123456789ll; one = 1;
  static float x; x = (float)1;
  { double r = (double)(++x); P(667, 0, r) }
  P(667, 0, x)
  P(667, 0, (x) + 1)
  P(667, 0, sizeof(x))
}
static void c668(void) {
  signed char s = (signed char)-1; one = 1;
  struct { int p : 3; int f : 5; unsigned q : 2; } x = {1, (int)2147483647, 1};
  { double r = (double)(x.f += s); P(668, 0, r) }
  P(668, 0, x.f)
  P(668, 0, x.p + x.q * 10)
  P(668, 0, ((int)x.f) + 1)
  P(668, 0, sizeof(x))
}
static void c669(void) {
  float s = (float)1; one = 1;
  unsigned short x = (unsigned short)20;
  { float r = (float)(x = s + one); P(669, 0, r) }
  P(669, 0, x)
}
static void c670(void) {
  unsigned long long s = (unsigned long long)3; one = 1;
  unsigned short x[3] = {(unsigned short)1, (unsigned short)1, (unsigned short)1};
  { float r = (float)(x[idx(1)] <<= s); P(670, 0, r) }
  P(670, 0, x[1])
}
static void c671(void) {
  unsigned s = (unsigned)7; one = 1;
  static double x; x = (double)2147483647;
  { double r = (double)(x -= s); P(671, 0, r) }
  P(671, 0, x)
}
static void c672(void) {
  float s = (float)2; one = 1;
  struct { short c; struct { char h; unsigned f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned)20;
  { unsigned r = (unsigned)(x->n[idx(1)].f[one] += s); P(672, 0, r) }
  P(672, 0, y.n[1].f[1])
}
static void c673(void) {
  unsigned long s = (unsigned long)7; one = 1;
  struct { char c; double f; char e; } x = {1, (double)1, 2};
  { double r = (double)(x.f += s); P(673, 0, r) }
  P(673, 0, x.f)
  P(673, 0, x.c + x.e)
}
static void c674(void) {
  long long s = (long long)-129; one = 1;
  _Bool y = (_Bool)0, *z = &y, **x = &z;
  { long long r = (long long)(**x += s); P(674, 0, r) }
  P(674, 0, **x)
}
static void c675(void) {
  char s = (char)7; one = 1;
  static char x; x = (char)0;
  { unsigned r = (unsigned)(x %= s); P(675, 0, r) }
  P(675, 0, x)
}
static void c676(void) {
  double s = (double)1; one = 1;
  struct { short c; struct { char h; short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (short)1;
  { unsigned char r = (unsigned char)((x->n[idx(1)].f[one])++); P(676, 0, r) }
  P(676, 0, y.n[1].f[1])
}
static void c677(void) {
  int s = (int)0; one = 1;
  unsigned char y[3] = {(unsigned char)3, (unsigned char)3, (unsigned char)3}, *x = y;
  { int r = (int)(x[idx(one)] <<= s); P(677, 0, r) }
  P(677, 0, x[1])
}
static void c678(void) {
  _Bool s = (_Bool)1; one = 1;
  static short x; x = (short)200;
  { unsigned r = (unsigned)(x >>= s); P(678, 0, r) }
  P(678, 0, x)
}
static void c679(void) {
  long s = (long)-129; one = 1;
  float x[3] = {(float)3, (float)3, (float)3};
  { double r = (double)(x[idx(1)] -= s * 1); P(679, 0, r) }
  P(679, 0, x[1])
  P(679, 0, (x[1]) + 1)
  P(679, 0, sizeof(x[1]))
}
static void c680(void) {
  unsigned char s = (unsigned char)3; one = 1;
  static unsigned x; x = (unsigned)1;
  { float r = (float)(x <<= s); P(680, 0, r) }
  P(680, 0, x)
}
static void c681(void) {
  unsigned long s = (unsigned long)-70000; one = 1;
  struct { unsigned p : 3; _Bool f : 1; unsigned q : 2; } x = {1, (_Bool)-70000, 1};
  { unsigned r = (unsigned)(x.f = s * 1); P(681, 0, r) }
  P(681, 0, x.f)
  P(681, 0, x.p + x.q * 10)
}
static void c682(void) {
  signed char s = (signed char)-0x123456789ll; one = 1;
  double x[3] = {(double)-70000, (double)-70000, (double)-70000};
  { double r = (double)(x[idx(1)] += s * 1); P(682, 0, r) }
  P(682, 0, x[1])
}
static void c683(void) {
  unsigned long s = (unsigned long)123456789; one = 1;
  long long y = (long long)100, *z = &y, **x = &z;
  { double r = (double)(**x += s); P(683, 0, r) }
  P(683, 0, **x)
}
static void c684(void) {
  unsigned long s = (unsigned long)0; one = 1;
  struct { int p : 3; int f : 17; unsigned q : 2; } x = {1, (int)-70000, 1};
  { float r = (float)(x.f = s); P(684, 0, r) }
  P(684, 0, x.f)
  P(684, 0, x.p + x.q * 10)
}
static void c685(void) {
  _Bool s = (_Bool)3; one = 1;
  int y[3] = {(int)30000, (int)30000, (int)30000}, *x = y;
  { float r = (float)(--x[idx(one)]); P(685, 0, r) }
  P(685, 0, x[1])
}
static void c686(void) {
  float s = (float)1; one = 1;
  struct { short c; struct { char h; signed char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (signed char)20;
  { unsigned char r = (unsigned char)((x->n[idx(1)].f[one])--); P(686, 0, r) }
  P(686, 0, y.n[1].f[1])
}
static void c687(void) {
  long long s = (long long)3; one = 1;
  unsigned y[4] = {(unsigned)-100, (unsigned)-100, (unsigned)-100, 1}, *x = y;
  { int r = (int)(--(*x++)); P(687, 0, r) }
  P(687, 0, y[0])
  P(687, 0, x - y)
  P(687, 0, y[1])
  P(687, 0, (y[0]) + 1)
  P(687, 0, sizeof(y[0]))
}
static void c688(void) {
  char s = (char)7; one = 1;
  float y[4] = {(float)123456789, (float)123456789, (float)123456789, 1}, *x = y;
  { double r = (double)(*x++ /= s + one); P(688, 0, r) }
  P(688, 0, y[0])
  P(688, 0, x - y)
  P(688, 0, y[1])
}
static void c689(void) {
  float s = (float)3; one = 1;
  signed char x = (signed char)20;
  { unsigned r = (unsigned)(x *= s); P(689, 0, r) }
  P(689, 0, x)
}
static void c690(void) {
  float s = (float)2; one = 1;
  static long x; x = (long)5;
  { float r = (float)((x)--); P(690, 0, r) }
  P(690, 0, x)
}
static void c691(void) {
  double s = (double)2; one = 1;
  struct { char c; unsigned long long f; char e; } x = {1, (unsigned long long)1, 2};
  { unsigned char r = (unsigned char)(x.f += s + one); P(691, 0, r) }
  P(691, 0, x.f)
  P(691, 0, x.c + x.e)
  P(691, 0, (x.f) + 1)
  P(691, 0, sizeof(x.f))
}
static void c692(void) {
  signed char s = (signed char)0; one = 1;
  unsigned char y = (unsigned char)100, *z = &y, **x = &z;
  { int r = (int)(**x <<= s); P(692, 0, r) }
  P(692, 0, **x)
  P(692, 0, (**x) + 1)
  P(692, 0, sizeof(**x))
}
static void c693(void) {
  unsigned char s = (unsigned char)2147483647; one = 1;
  unsigned long y = (unsigned long)-70000, *x = &y;
  { long long r = (long long)((*x)++); P(693, 0, r) }
  P(693, 0, *x)
}
static void c694(void) {
  unsigned char s = (unsigned char)7; one = 1;
  static double x; x = (double)200;
  { double r = (double)(x = s * 1); P(694, 0, r) }
  P(694, 0, x)
  P(694, 0, (x) + 1)
  P(694, 0, sizeof(x))
}
static void c695(void) {
  unsigned short s = (unsigned short)-1; one = 1;
  unsigned char y = (unsigned char)127, *x = &y;
  { float r = (float)(*x -= s * 1); P(695, 0, r) }
  P(695, 0, *x)
}
static void c696(void) {
  float s = (float)3; one = 1;
  struct { short p : 3; short f : 9; unsigned q : 2; } x = {1, (short)5, 1};
  { double r = (double)(++x.f); P(696, 0, r) }
  P(696, 0, x.f)
  P(696, 0, x.p + x.q * 10)
}
static void c697(void) {
  double s = (double)-100; one = 1;
  float x = (float)127;
  { double r = (double)((x)++); P(697, 0, r) }
  P(697, 0, x)
}
static void c698(void) {
  float s = (float)2; one = 1;
  long y[4] = {(long)1, (long)1, (long)1, 1}, *x = y;
  { unsigned r = (unsigned)(*x++ = s + one); P(698, 0, r) }
  P(698, 0, y[0])
  P(698, 0, x - y)
  P(698, 0, y[1])
}
static void c699(void) {
  unsigned s = (unsigned)-100; one = 1;
  unsigned x = (unsigned)123456789;
  { long long r = (long long)(x = s); P(699, 0, r) }
  P(699, 0, x)
}
static void c700(void) {
  unsigned long s = (unsigned long)123456789; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)0, 1};
  { double r = (double)(x.f |= s * 1); P(700, 0, r) }
  P(700, 0, x.f)
  P(700, 0, x.p + x.q * 10)
}
static void c701(void) {
  unsigned long s = (unsigned long)1; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)1, 1};
  { unsigned r = (unsigned)(x.f <<= s); P(701, 0, r) }
  P(701, 0, x.f)
  P(701, 0, x.p + x.q * 10)
  P(701, 0, ((int)x.f) + 1)
  P(701, 0, sizeof(x))
}
static void c702(void) {
  _Bool s = (_Bool)0; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)0, 1};
  { unsigned r = (unsigned)(x.f >>= s); P(702, 0, r) }
  P(702, 0, x.f)
  P(702, 0, x.p + x.q * 10)
}
static void c703(void) {
  float s = (float)2; one = 1;
  struct { unsigned p : 3; unsigned f : 31; unsigned q : 2; } x = {1, (unsigned)20, 1};
  { int r = (int)(x.f = s); P(703, 0, r) }
  P(703, 0, x.f)
  P(703, 0, x.p + x.q * 10)
  P(703, 0, ((int)x.f) + 1)
  P(703, 0, sizeof(x))
}
static void c704(void) {
  int s = (int)-70000; one = 1;
  int y[4] = {(int)100, (int)100, (int)100, 1}, *x = y;
  { float r = (float)(*x++ ^= s); P(704, 0, r) }
  P(704, 0, y[0])
  P(704, 0, x - y)
  P(704, 0, y[1])
  P(704, 0, (y[0]) + 1)
  P(704, 0, sizeof(y[0]))
}
static void c705(void) {
  int s = (int)1; one = 1;
  struct { unsigned p : 3; unsigned f : 7; unsigned q : 2; } x = {1, (unsigned)5, 1};
  { unsigned char r = (unsigned char)(x.f = s); P(705, 0, r) }
  P(705, 0, x.f)
  P(705, 0, x.p + x.q * 10)
}
static void c706(void) {
  char s = (char)-100; one = 1;
  float y = (float)200, *z = &y, **x = &z;
  { double r = (double)(**x = s); P(706, 0, r) }
  P(706, 0, **x)
  P(706, 0, (**x) + 1)
  P(706, 0, sizeof(**x))
}
static void c707(void) {
  float s = (float)-3; one = 1;
  float x = (float)100;
  { double r = (double)(x *= s + one); P(707, 0, r) }
  P(707, 0, x)
}
static void c708(void) {
  double s = (double)3; one = 1;
  static signed char x; x = (signed char)1;
  { unsigned char r = (unsigned char)(x = s); P(708, 0, r) }
  P(708, 0, x)
  P(708, 0, (x) + 1)
  P(708, 0, sizeof(x))
}
static void c709(void) {
  float s = (float)3; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)20, 1};
  { long long r = (long long)(x.f *= s * 1); P(709, 0, r) }
  P(709, 0, x.f)
  P(709, 0, x.p + x.q * 10)
}
static void c710(void) {
  float s = (float)0x123456789ll; one = 1;
  struct { char c; double f; char e; } x = {1, (double)-100, 2};
  { double r = (double)(--x.f); P(710, 0, r) }
  P(710, 0, x.f)
  P(710, 0, x.c + x.e)
}
static void c711(void) {
  unsigned long s = (unsigned long)1; one = 1;
  unsigned char y = (unsigned char)0x123456789ll, *x = &y;
  { unsigned char r = (unsigned char)(*x += s * 1); P(711, 0, r) }
  P(711, 0, *x)
}
static void c712(void) {
  unsigned char s = (unsigned char)-129; one = 1;
  struct { char c; short f; char e; } x = {1, (short)1, 2};
  { double r = (double)(x.f |= s); P(712, 0, r) }
  P(712, 0, x.f)
  P(712, 0, x.c + x.e)
  P(712, 0, (x.f) + 1)
  P(712, 0, sizeof(x.f))
}
static void c713(void) {
  _Bool s = (_Bool)0x123456789ll; one = 1;
  short y[4] = {(short)7, (short)7, (short)7, 1}, *x = y;
  { unsigned char r = (unsigned char)(*x++ -= s); P(713, 0, r) }
  P(713, 0, y[0])
  P(713, 0, x - y)
  P(713, 0, y[1])
}
static void c714(void) {
  signed char s = (signed char)2147483647; one = 1;
  struct { char c; double f; char e; } x = {1, (double)30000, 2};
  { double r = (double)(x.f += s + one); P(714, 0, r) }
  P(714, 0, x.f)
  P(714, 0, x.c + x.e)
}
static void c715(void) {
  long long s = (long long)-0x123456789ll; one = 1;
  double y[4] = {(double)-129, (double)-129, (double)-129, 1}, *x = y;
  { double r = (double)(--(*x++)); P(715, 0, r) }
  P(715, 0, y[0])
  P(715, 0, x - y)
  P(715, 0, y[1])
}
static void c716(void) {
  unsigned char s = (unsigned char)0; one = 1;
  float x[3] = {(float)100, (float)100, (float)100};
  { double r = (double)(x[idx(1)] += s); P(716, 0, r) }
  P(716, 0, x[1])
}
static void c717(void) {
  float s = (float)2; one = 1;
  short y = (short)1, *z = &y, **x = &z;
  { double r = (double)((**x)++); P(717, 0, r) }
  P(717, 0, **x)
}
static void c718(void) {
  _Bool s = (_Bool)7; one = 1;
  char y[3] = {(char)70000, (char)70000, (char)70000}, *x = y;
  { unsigned char r = (unsigned char)((x[idx(one)])--); P(718, 0, r) }
  P(718, 0, x[1])
}
static void c719(void) {
  long long s = (long long)123456789; one = 1;
  long long x[3] = {(long long)-129, (long long)-129, (long long)-129};
  { float r = (float)((x[idx(1)])++); P(719, 0, r) }
  P(719, 0, x[1])
}
static void c720(void) {
  short s = (short)-100; one = 1;
  struct { char c; int f; char e; } x = {1, (int)0x123456789ll, 2};
  { unsigned r = (unsigned)(x.f -= s); P(720, 0, r) }
  P(720, 0, x.f)
  P(720, 0, x.c + x.e)
}
static void c721(void) {
  unsigned short s = (unsigned short)0; one = 1;
  struct { short c; struct { char h; long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (long)-1;
  { unsigned char r = (unsigned char)(++x->n[idx(1)].f[one]); P(721, 0, r) }
  P(721, 0, y.n[1].f[1])
}
static void c722(void) {
  long long s = (long long)70000; one = 1;
  int x[3] = {(int)3, (int)3, (int)3};
  { long long r = (long long)(--x[idx(1)]); P(722, 0, r) }
  P(722, 0, x[1])
}
static void c723(void) {
  char s = (char)2147483647; one = 1;
  struct { char c; int f; char e; } x = {1, (int)-70000, 2};
  { unsigned r = (unsigned)(x.f -= s); P(723, 0, r) }
  P(723, 0, x.f)
  P(723, 0, x.c + x.e)
}
static void c724(void) {
  int s = (int)100; one = 1;
  struct { unsigned p : 3; _Bool f : 1; unsigned q : 2; } x = {1, (_Bool)-70000, 1};
  { int r = (int)(++x.f); P(724, 0, r) }
  P(724, 0, x.f)
  P(724, 0, x.p + x.q * 10)
}
static void c725(void) {
  long long s = (long long)70000; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)1, 1};
  { long long r = (long long)(x.f = s); P(725, 0, r) }
  P(725, 0, x.f)
  P(725, 0, x.p + x.q * 10)
}
static void c726(void) {
  unsigned long long s = (unsigned long long)-5; one = 1;
  short y = (short)0x123456789ll, *x = &y;
  { int r = (int)(*x %= s); P(726, 0, r) }
  P(726, 0, *x)
}
static void c727(void) {
  float s = (float)-100; one = 1;
  struct { char c; float f; char e; } x = {1, (float)123456789, 2};
  { double r = (double)(x.f -= s * 1); P(727, 0, r) }
  P(727, 0, x.f)
  P(727, 0, x.c + x.e)
}
static void c728(void) {
  unsigned long s = (unsigned long)-3; one = 1;
  long y = (long)7, *x = &y;
  { double r = (double)(*x *= s); P(728, 0, r) }
  P(728, 0, *x)
}
static void c729(void) {
  float s = (float)2; one = 1;
  _Bool y[4] = {(_Bool)20, (_Bool)20, (_Bool)20, 1}, *x = y;
  { long long r = (long long)(*x++ += s * 1); P(729, 0, r) }
  P(729, 0, y[0])
  P(729, 0, x - y)
  P(729, 0, y[1])
  P(729, 0, (y[0]) + 1)
  P(729, 0, sizeof(y[0]))
}
static void c730(void) {
  _Bool s = (_Bool)70000; one = 1;
  double x[3] = {(double)7, (double)7, (double)7};
  { double r = (double)((x[idx(1)])--); P(730, 0, r) }
  P(730, 0, x[1])
}
static void c731(void) {
  int s = (int)127; one = 1;
  _Bool x[3] = {(_Bool)123456789, (_Bool)123456789, (_Bool)123456789};
  { float r = (float)(x[idx(1)] = s + one); P(731, 0, r) }
  P(731, 0, x[1])
  P(731, 0, (x[1]) + 1)
  P(731, 0, sizeof(x[1]))
}
static void c732(void) {
  char s = (char)200; one = 1;
  unsigned long long y = (unsigned long long)3, *x = &y;
  { long long r = (long long)(--*x); P(732, 0, r) }
  P(732, 0, *x)
}
static void c733(void) {
  double s = (double)3; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)20, 1};
  { long long r = (long long)(x.f *= s + one); P(733, 0, r) }
  P(733, 0, x.f)
  P(733, 0, x.p + x.q * 10)
}
static void c734(void) {
  double s = (double)1; one = 1;
  char x[3] = {(char)1, (char)1, (char)1};
  { unsigned char r = (unsigned char)(++x[idx(1)]); P(734, 0, r) }
  P(734, 0, x[1])
}
static void c735(void) {
  unsigned long long s = (unsigned long long)123456789; one = 1;
  char x = (char)7;
  { long long r = (long long)(x ^= s * 1); P(735, 0, r) }
  P(735, 0, x)
  P(735, 0, (x) + 1)
  P(735, 0, sizeof(x))
}
static void c736(void) {
  int s = (int)123456789; one = 1;
  unsigned long long y = (unsigned long long)2147483647, *z = &y, **x = &z;
  { unsigned r = (unsigned)(**x += s + one); P(736, 0, r) }
  P(736, 0, **x)
}
static void c737(void) {
  float s = (float)3; one = 1;
  struct { short c; struct { char h; short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (short)20;
  { unsigned r = (unsigned)(x->n[idx(1)].f[one] /= s + one); P(737, 0, r) }
  P(737, 0, y.n[1].f[1])
  P(737, 0, (y.n[1].f[1]) + 1)
  P(737, 0, sizeof(y.n[1].f[1]))
}
static void c738(void) {
  float s = (float)1; one = 1;
  struct { char c; long long f; char e; } x = {1, (long long)20, 2};
  { unsigned r = (unsigned)(x.f = s); P(738, 0, r) }
  P(738, 0, x.f)
  P(738, 0, x.c + x.e)
}
static void c739(void) {
  unsigned s = (unsigned)7; one = 1;
  struct { char c; unsigned short f; char e; } x = {1, (unsigned short)-70000, 2};
  { double r = (double)(x.f /= s); P(739, 0, r) }
  P(739, 0, x.f)
  P(739, 0, x.c + x.e)
  P(739, 0, (x.f) + 1)
  P(739, 0, sizeof(x.f))
}
static void c740(void) {
  int s = (int)70000; one = 1;
  signed char y[4] = {(signed char)70000, (signed char)70000, (signed char)70000, 1}, *x = y;
  { long long r = (long long)((*x++)--); P(740, 0, r) }
  P(740, 0, y[0])
  P(740, 0, x - y)
  P(740, 0, y[1])
  P(740, 0, (y[0]) + 1)
  P(740, 0, sizeof(y[0]))
}
static void c741(void) {
  double s = (double)70000; one = 1;
  struct { short c; struct { char h; double f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (double)30000;
  { double r = (double)(x->n[idx(1)].f[one] += s); P(741, 0, r) }
  P(741, 0, y.n[1].f[1])
}
static void c742(void) {
  signed char s = (signed char)-70000; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)-70000, 1};
  { float r = (float)(x.f |= s); P(742, 0, r) }
  P(742, 0, x.f)
  P(742, 0, x.p + x.q * 10)
}
static void c743(void) {
  char s = (char)2147483647; one = 1;
  _Bool x = (_Bool)-70000;
  { long long r = (long long)(x |= s); P(743, 0, r) }
  P(743, 0, x)
}
static void c744(void) {
  float s = (float)123456789; one = 1;
  struct { char c; float f; char e; } x = {1, (float)1, 2};
  { double r = (double)(x.f += s); P(744, 0, r) }
  P(744, 0, x.f)
  P(744, 0, x.c + x.e)
}
static void c745(void) {
  float s = (float)2; one = 1;
  struct { char c; int f; char e; } x = {1, (int)20, 2};
  { double r = (double)(x.f = s * 1); P(745, 0, r) }
  P(745, 0, x.f)
  P(745, 0, x.c + x.e)
}
static void c746(void) {
  long s = (long)100; one = 1;
  double x = (double)3;
  { double r = (double)(x = s); P(746, 0, r) }
  P(746, 0, x)
}
static void c747(void) {
  unsigned char s = (unsigned char)2147483647; one = 1;
  struct { char c; unsigned long f; char e; } x = {1, (unsigned long)-100, 2};
  { double r = (double)(x.f |= s * 1); P(747, 0, r) }
  P(747, 0, x.f)
  P(747, 0, x.c + x.e)
}
static void c748(void) {
  double s = (double)2; one = 1;
  unsigned char y = (unsigned char)5, *x = &y;
  { int r = (int)((*x)++); P(748, 0, r) }
  P(748, 0, *x)
}
static void c749(void) {
  char s = (char)30000; one = 1;
  float x = (float)-0x123456789ll;
  { double r = (double)(x = s * 1); P(749, 0, r) }
  P(749, 0, x)
}
static void c750(void) {
  unsigned s = (unsigned)-3; one = 1;
  static unsigned short x; x = (unsigned short)100;
  { unsigned r = (unsigned)(x *= s); P(750, 0, r) }
  P(750, 0, x)
}
static void c751(void) {
  signed char s = (signed char)100; one = 1;
  double x = (double)-129;
  { double r = (double)(x /= s); P(751, 0, r) }
  P(751, 0, x)
}
static void c752(void) {
  double s = (double)200; one = 1;
  struct { short c; struct { char h; double f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (double)7;
  { double r = (double)(x->n[idx(1)].f[one] = s + one); P(752, 0, r) }
  P(752, 0, y.n[1].f[1])
}
static void c753(void) {
  signed char s = (signed char)-0x123456789ll; one = 1;
  unsigned long long y = (unsigned long long)123456789, *x = &y;
  { long long r = (long long)(*x |= s); P(753, 0, r) }
  P(753, 0, *x)
}
static void c754(void) {
  long s = (long)3; one = 1;
  struct { short c; struct { char h; signed char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (signed char)2147483647;
  { unsigned r = (unsigned)((x->n[idx(1)].f[one])++); P(754, 0, r) }
  P(754, 0, y.n[1].f[1])
}
static void c755(void) {
  long s = (long)100; one = 1;
  long x[3] = {(long)0x123456789ll, (long)0x123456789ll, (long)0x123456789ll};
  { long long r = (long long)((x[idx(1)])++); P(755, 0, r) }
  P(755, 0, x[1])
  P(755, 0, (x[1]) + 1)
  P(755, 0, sizeof(x[1]))
}
static void c756(void) {
  long s = (long)70000; one = 1;
  unsigned y[4] = {(unsigned)70000, (unsigned)70000, (unsigned)70000, 1}, *x = y;
  { float r = (float)(++(*x++)); P(756, 0, r) }
  P(756, 0, y[0])
  P(756, 0, x - y)
  P(756, 0, y[1])
}
static void c757(void) {
  unsigned short s = (unsigned short)-1; one = 1;
  struct { short c; struct { char h; unsigned short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned short)-1;
  { float r = (float)((x->n[idx(1)].f[one])++); P(757, 0, r) }
  P(757, 0, y.n[1].f[1])
}
static void c758(void) {
  unsigned char s = (unsigned char)30000; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)-1, 1};
  { long long r = (long long)(--x.f); P(758, 0, r) }
  P(758, 0, x.f)
  P(758, 0, x.p + x.q * 10)
}
static void c759(void) {
  unsigned short s = (unsigned short)123456789; one = 1;
  unsigned long long y = (unsigned long long)100, *x = &y;
  { double r = (double)(*x = s); P(759, 0, r) }
  P(759, 0, *x)
  P(759, 0, (*x) + 1)
  P(759, 0, sizeof(*x))
}
static void c760(void) {
  int s = (int)127; one = 1;
  struct { char c; unsigned char f; char e; } x = {1, (unsigned char)123456789, 2};
  { double r = (double)(x.f += s); P(760, 0, r) }
  P(760, 0, x.f)
  P(760, 0, x.c + x.e)
}
static void c761(void) {
  unsigned short s = (unsigned short)5; one = 1;
  struct { unsigned p : 3; _Bool f : 1; unsigned q : 2; } x = {1, (_Bool)7, 1};
  { double r = (double)(x.f *= s); P(761, 0, r) }
  P(761, 0, x.f)
  P(761, 0, x.p + x.q * 10)
}
static void c762(void) {
  unsigned long s = (unsigned long)-100; one = 1;
  struct { unsigned p : 3; unsigned f : 31; unsigned q : 2; } x = {1, (unsigned)-100, 1};
  { double r = (double)(++x.f); P(762, 0, r) }
  P(762, 0, x.f)
  P(762, 0, x.p + x.q * 10)
}
static void c763(void) {
  unsigned s = (unsigned)-1; one = 1;
  float y = (float)-129, *x = &y;
  { double r = (double)(*x = s + one); P(763, 0, r) }
  P(763, 0, *x)
  P(763, 0, (*x) + 1)
  P(763, 0, sizeof(*x))
}
static void c764(void) {
  int s = (int)30000; one = 1;
  unsigned char y = (unsigned char)2147483647, *z = &y, **x = &z;
  { float r = (float)(**x |= s + one); P(764, 0, r) }
  P(764, 0, **x)
}
static void c765(void) {
  double s = (double)2; one = 1;
  static unsigned x; x = (unsigned)20;
  { double r = (double)((x)++); P(765, 0, r) }
  P(765, 0, x)
  P(765, 0, (x) + 1)
  P(765, 0, sizeof(x))
}
static void c766(void) {
  double s = (double)3; one = 1;
  long x = (long)20;
  { unsigned r = (unsigned)(x += s); P(766, 0, r) }
  P(766, 0, x)
}
static void c767(void) {
  unsigned s = (unsigned)-1; one = 1;
  long y = (long)0x123456789ll, *x = &y;
  { int r = (int)(*x += s + one); P(767, 0, r) }
  P(767, 0, *x)
  P(767, 0, (*x) + 1)
  P(767, 0, sizeof(*x))
}
static void c768(void) {
  unsigned s = (unsigned)2147483647; one = 1;
  struct { char c; signed char f; char e; } x = {1, (signed char)7, 2};
  { int r = (int)((x.f)--); P(768, 0, r) }
  P(768, 0, x.f)
  P(768, 0, x.c + x.e)
}
static void c769(void) {
  int s = (int)2; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)1, 1};
  { unsigned char r = (unsigned char)(x.f <<= s); P(769, 0, r) }
  P(769, 0, x.f)
  P(769, 0, x.p + x.q * 10)
}
static void c770(void) {
  unsigned short s = (unsigned short)2147483647; one = 1;
  _Bool y[4] = {(_Bool)70000, (_Bool)70000, (_Bool)70000, 1}, *x = y;
  { unsigned r = (unsigned)(*x++ = s + one); P(770, 0, r) }
  P(770, 0, y[0])
  P(770, 0, x - y)
  P(770, 0, y[1])
}
static void c771(void) {
  signed char s = (signed char)70000; one = 1;
  struct { char c; unsigned f; char e; } x = {1, (unsigned)3, 2};
  { double r = (double)(x.f -= s); P(771, 0, r) }
  P(771, 0, x.f)
  P(771, 0, x.c + x.e)
}
static void c772(void) {
  unsigned char s = (unsigned char)127; one = 1;
  static double x; x = (double)7;
  { double r = (double)(--x); P(772, 0, r) }
  P(772, 0, x)
  P(772, 0, (x) + 1)
  P(772, 0, sizeof(x))
}
static void c773(void) {
  int s = (int)3; one = 1;
  unsigned long long y = (unsigned long long)0x123456789ll, *x = &y;
  { int r = (int)(*x >>= s); P(773, 0, r) }
  P(773, 0, *x)
  P(773, 0, (*x) + 1)
  P(773, 0, sizeof(*x))
}
static void c774(void) {
  long long s = (long long)-100; one = 1;
  double y[4] = {(double)200, (double)200, (double)200, 1}, *x = y;
  { double r = (double)((*x++)++); P(774, 0, r) }
  P(774, 0, y[0])
  P(774, 0, x - y)
  P(774, 0, y[1])
}
static void c775(void) {
  float s = (float)2; one = 1;
  char y = (char)20, *z = &y, **x = &z;
  { long long r = (long long)((**x)--); P(775, 0, r) }
  P(775, 0, **x)
}
static void c776(void) {
  unsigned long s = (unsigned long)7; one = 1;
  static unsigned x; x = (unsigned)200;
  { unsigned r = (unsigned)((x)--); P(776, 0, r) }
  P(776, 0, x)
}
static void c777(void) {
  short s = (short)-0x123456789ll; one = 1;
  struct { char c; _Bool f; char e; } x = {1, (_Bool)7, 2};
  { long long r = (long long)(x.f -= s); P(777, 0, r) }
  P(777, 0, x.f)
  P(777, 0, x.c + x.e)
  P(777, 0, (x.f) + 1)
  P(777, 0, sizeof(x.f))
}
static void c778(void) {
  short s = (short)5; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)7, 1};
  { float r = (float)(x.f *= s + one); P(778, 0, r) }
  P(778, 0, x.f)
  P(778, 0, x.p + x.q * 10)
}
static void c779(void) {
  unsigned long long s = (unsigned long long)-0x123456789ll; one = 1;
  struct { unsigned p : 3; unsigned f : 31; unsigned q : 2; } x = {1, (unsigned)-1, 1};
  { unsigned r = (unsigned)(x.f += s * 1); P(779, 0, r) }
  P(779, 0, x.f)
  P(779, 0, x.p + x.q * 10)
}
static void c780(void) {
  signed char s = (signed char)-129; one = 1;
  struct { short c; struct { char h; signed char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (signed char)3;
  { unsigned r = (unsigned)(x->n[idx(1)].f[one] += s); P(780, 0, r) }
  P(780, 0, y.n[1].f[1])
}
static void c781(void) {
  _Bool s = (_Bool)0; one = 1;
  unsigned long long y[3] = {(unsigned long long)1, (unsigned long long)1, (unsigned long long)1}, *x = y;
  { long long r = (long long)((x[idx(one)])++); P(781, 0, r) }
  P(781, 0, x[1])
  P(781, 0, (x[1]) + 1)
  P(781, 0, sizeof(x[1]))
}
static void c782(void) {
  signed char s = (signed char)3; one = 1;
  struct { short c; struct { char h; unsigned char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned char)-129;
  { long long r = (long long)(--x->n[idx(1)].f[one]); P(782, 0, r) }
  P(782, 0, y.n[1].f[1])
  P(782, 0, (y.n[1].f[1]) + 1)
  P(782, 0, sizeof(y.n[1].f[1]))
}
static void c783(void) {
  unsigned short s = (unsigned short)3; one = 1;
  short y[3] = {(short)1, (short)1, (short)1}, *x = y;
  { long long r = (long long)(x[idx(one)] <<= s); P(783, 0, r) }
  P(783, 0, x[1])
}
static void c784(void) {
  int s = (int)7; one = 1;
  static long long x; x = (long long)30000;
  { unsigned r = (unsigned)(x %= s); P(784, 0, r) }
  P(784, 0, x)
}
static void c785(void) {
  unsigned s = (unsigned)0; one = 1;
  struct { char c; unsigned long f; char e; } x = {1, (unsigned long)3, 2};
  { int r = (int)(x.f <<= s); P(785, 0, r) }
  P(785, 0, x.f)
  P(785, 0, x.c + x.e)
}
static void c786(void) {
  float s = (float)2; one = 1;
  _Bool y[3] = {(_Bool)5, (_Bool)5, (_Bool)5}, *x = y;
  { float r = (float)(x[idx(one)] += s * 1); P(786, 0, r) }
  P(786, 0, x[1])
  P(786, 0, (x[1]) + 1)
  P(786, 0, sizeof(x[1]))
}
static void c787(void) {
  float s = (float)3; one = 1;
  long long y = (long long)5, *z = &y, **x = &z;
  { int r = (int)(++**x); P(787, 0, r) }
  P(787, 0, **x)
}
static void c788(void) {
  char s = (char)70000; one = 1;
  struct { short p : 3; short f : 9; unsigned q : 2; } x = {1, (short)100, 1};
  { float r = (float)(--x.f); P(788, 0, r) }
  P(788, 0, x.f)
  P(788, 0, x.p + x.q * 10)
  P(788, 0, ((int)x.f) + 1)
  P(788, 0, sizeof(x))
}
static void c789(void) {
  double s = (double)3; one = 1;
  char x[3] = {(char)20, (char)20, (char)20};
  { int r = (int)(x[idx(1)] = s + one); P(789, 0, r) }
  P(789, 0, x[1])
}
static void c790(void) {
  short s = (short)-100; one = 1;
  struct { short c; struct { char h; long long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (long long)-100;
  { float r = (float)((x->n[idx(1)].f[one])++); P(790, 0, r) }
  P(790, 0, y.n[1].f[1])
  P(790, 0, (y.n[1].f[1]) + 1)
  P(790, 0, sizeof(y.n[1].f[1]))
}
static void c791(void) {
  double s = (double)3; one = 1;
  static unsigned short x; x = (unsigned short)5;
  { long long r = (long long)(x *= s); P(791, 0, r) }
  P(791, 0, x)
}
static void c792(void) {
  unsigned long s = (unsigned long)-3; one = 1;
  float y[3] = {(float)7, (float)7, (float)7}, *x = y;
  { double r = (double)(x[idx(one)] *= s); P(792, 0, r) }
  P(792, 0, x[1])
  P(792, 0, (x[1]) + 1)
  P(792, 0, sizeof(x[1]))
}
static void c793(void) {
  char s = (char)2; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)1, 1};
  { int r = (int)(x.f <<= s); P(793, 0, r) }
  P(793, 0, x.f)
  P(793, 0, x.p + x.q * 10)
  P(793, 0, ((int)x.f) + 1)
  P(793, 0, sizeof(x))
}
static void c794(void) {
  unsigned s = (unsigned)3; one = 1;
  long x[3] = {(long)-129, (long)-129, (long)-129};
  { long long r = (long long)(x[idx(1)] /= s + one); P(794, 0, r) }
  P(794, 0, x[1])
  P(794, 0, (x[1]) + 1)
  P(794, 0, sizeof(x[1]))
}
static void c795(void) {
  double s = (double)1; one = 1;
  unsigned char y[3] = {(unsigned char)20, (unsigned char)20, (unsigned char)20}, *x = y;
  { double r = (double)(x[idx(one)] += s); P(795, 0, r) }
  P(795, 0, x[1])
}
static void c796(void) {
  unsigned short s = (unsigned short)0; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)-1, 1};
  { double r = (double)(x.f |= s); P(796, 0, r) }
  P(796, 0, x.f)
  P(796, 0, x.p + x.q * 10)
  P(796, 0, ((int)x.f) + 1)
  P(796, 0, sizeof(x))
}
static void c797(void) {
  unsigned short s = (unsigned short)100; one = 1;
  unsigned short y = (unsigned short)100, *z = &y, **x = &z;
  { unsigned char r = (unsigned char)(**x /= s + one); P(797, 0, r) }
  P(797, 0, **x)
}
static void c798(void) {
  unsigned s = (unsigned)2147483647; one = 1;
  static float x; x = (float)3;
  { double r = (double)((x)--); P(798, 0, r) }
  P(798, 0, x)
}
static void c799(void) {
  long long s = (long long)7; one = 1;
  static double x; x = (double)0x123456789ll;
  { double r = (double)(++x); P(799, 0, r) }
  P(799, 0, x)
  P(799, 0, (x) + 1)
  P(799, 0, sizeof(x))
}
static void c800(void) {
  float s = (float)127; one = 1;
  double y[4] = {(double)127, (double)127, (double)127, 1}, *x = y;
  { double r = (double)(*x++ += s * 1); P(800, 0, r) }
  P(800, 0, y[0])
  P(800, 0, x - y)
  P(800, 0, y[1])
}
static void c801(void) {
  short s = (short)30000; one = 1;
  unsigned char y[4] = {(unsigned char)0, (unsigned char)0, (unsigned char)0, 1}, *x = y;
  { float r = (float)(++(*x++)); P(801, 0, r) }
  P(801, 0, y[0])
  P(801, 0, x - y)
  P(801, 0, y[1])
}
static void c802(void) {
  double s = (double)7; one = 1;
  struct { char c; float f; char e; } x = {1, (float)7, 2};
  { double r = (double)(x.f /= s + one); P(802, 0, r) }
  P(802, 0, x.f)
  P(802, 0, x.c + x.e)
}
static void c803(void) {
  long s = (long)-70000; one = 1;
  struct { char c; long long f; char e; } x = {1, (long long)7, 2};
  { unsigned r = (unsigned)(++x.f); P(803, 0, r) }
  P(803, 0, x.f)
  P(803, 0, x.c + x.e)
  P(803, 0, (x.f) + 1)
  P(803, 0, sizeof(x.f))
}
static void c804(void) {
  float s = (float)1; one = 1;
  short y[4] = {(short)20, (short)20, (short)20, 1}, *x = y;
  { long long r = (long long)(*x++ /= s); P(804, 0, r) }
  P(804, 0, y[0])
  P(804, 0, x - y)
  P(804, 0, y[1])
}
static void c805(void) {
  unsigned long s = (unsigned long)-70000; one = 1;
  signed char y[3] = {(signed char)-0x123456789ll, (signed char)-0x123456789ll, (signed char)-0x123456789ll}, *x = y;
  { double r = (double)(x[idx(one)] ^= s); P(805, 0, r) }
  P(805, 0, x[1])
  P(805, 0, (x[1]) + 1)
  P(805, 0, sizeof(x[1]))
}
static void c806(void) {
  long s = (long)1; one = 1;
  float y = (float)1, *x = &y;
  { double r = (double)((*x)--); P(806, 0, r) }
  P(806, 0, *x)
}
static void c807(void) {
  double s = (double)0; one = 1;
  struct { char c; double f; char e; } x = {1, (double)0, 2};
  { double r = (double)(++x.f); P(807, 0, r) }
  P(807, 0, x.f)
  P(807, 0, x.c + x.e)
  P(807, 0, (x.f) + 1)
  P(807, 0, sizeof(x.f))
}
static void c808(void) {
  unsigned long long s = (unsigned long long)-0x123456789ll; one = 1;
  float y = (float)100, *x = &y;
  { double r = (double)(*x = s * 1); P(808, 0, r) }
  P(808, 0, *x)
}
static void c809(void) {
  long long s = (long long)0; one = 1;
  struct { unsigned p : 3; unsigned f : 7; unsigned q : 2; } x = {1, (unsigned)-129, 1};
  { unsigned char r = (unsigned char)(x.f += s + one); P(809, 0, r) }
  P(809, 0, x.f)
  P(809, 0, x.p + x.q * 10)
  P(809, 0, ((int)x.f) + 1)
  P(809, 0, sizeof(x))
}
static void c810(void) {
  float s = (float)1; one = 1;
  char y[4] = {(char)20, (char)20, (char)20, 1}, *x = y;
  { long long r = (long long)((*x++)++); P(810, 0, r) }
  P(810, 0, y[0])
  P(810, 0, x - y)
  P(810, 0, y[1])
}
static void c811(void) {
  int s = (int)3; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)90, 1};
  { int r = (int)(x.f -= s + one); P(811, 0, r) }
  P(811, 0, x.f)
  P(811, 0, x.p + x.q * 10)
}
static void c812(void) {
  long s = (long)-100; one = 1;
  struct { short c; struct { char h; double f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (double)-1;
  { double r = (double)((x->n[idx(1)].f[one])++); P(812, 0, r) }
  P(812, 0, y.n[1].f[1])
}
static void c813(void) {
  float s = (float)3; one = 1;
  struct { char c; float f; char e; } x = {1, (float)-100, 2};
  { double r = (double)(x.f /= s * 1); P(813, 0, r) }
  P(813, 0, x.f)
  P(813, 0, x.c + x.e)
}
static void c814(void) {
  _Bool s = (_Bool)1; one = 1;
  struct { char c; unsigned long long f; char e; } x = {1, (unsigned long long)2147483647, 2};
  { int r = (int)(x.f -= s * 1); P(814, 0, r) }
  P(814, 0, x.f)
  P(814, 0, x.c + x.e)
}
static void c815(void) {
  float s = (float)3; one = 1;
  unsigned x = (unsigned)5;
  { unsigned char r = (unsigned char)(x *= s); P(815, 0, r) }
  P(815, 0, x)
}
static void c816(void) {
  long s = (long)127; one = 1;
  unsigned long y[3] = {(unsigned long)2147483647, (unsigned long)2147483647, (unsigned long)2147483647}, *x = y;
  { unsigned r = (unsigned)(x[idx(one)] |= s); P(816, 0, r) }
  P(816, 0, x[1])
  P(816, 0, (x[1]) + 1)
  P(816, 0, sizeof(x[1]))
}
static void c817(void) {
  char s = (char)11; one = 1;
  struct { short c; struct { char h; long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (long)100;
  { float r = (float)(x->n[idx(1)].f[one] *= s); P(817, 0, r) }
  P(817, 0, y.n[1].f[1])
  P(817, 0, (y.n[1].f[1]) + 1)
  P(817, 0, sizeof(y.n[1].f[1]))
}
static void c818(void) {
  signed char s = (signed char)-1; one = 1;
  unsigned long long x[3] = {(unsigned long long)-129, (unsigned long long)-129, (unsigned long long)-129};
  { unsigned r = (unsigned)(x[idx(1)] += s); P(818, 0, r) }
  P(818, 0, x[1])
}
static void c819(void) {
  signed char s = (signed char)127; one = 1;
  struct { short c; struct { char h; signed char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (signed char)127;
  { float r = (float)((x->n[idx(1)].f[one])++); P(819, 0, r) }
  P(819, 0, y.n[1].f[1])
  P(819, 0, (y.n[1].f[1]) + 1)
  P(819, 0, sizeof(y.n[1].f[1]))
}
static void c820(void) {
  unsigned s = (unsigned)3; one = 1;
  unsigned short x = (unsigned short)-0x123456789ll;
  { int r = (int)(x %= s); P(820, 0, r) }
  P(820, 0, x)
}
static void c821(void) {
  unsigned short s = (unsigned short)100; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)200, 1};
  { double r = (double)(x.f |= s); P(821, 0, r) }
  P(821, 0, x.f)
  P(821, 0, x.p + x.q * 10)
}
static void c822(void) {
  double s = (double)1; one = 1;
  long y[4] = {(long)5, (long)5, (long)5, 1}, *x = y;
  { long long r = (long long)(*x++ *= s * 1); P(822, 0, r) }
  P(822, 0, y[0])
  P(822, 0, x - y)
  P(822, 0, y[1])
}
static void c823(void) {
  float s = (float)1; one = 1;
  unsigned char y[3] = {(unsigned char)1, (unsigned char)1, (unsigned char)1}, *x = y;
  { int r = (int)(x[idx(one)] *= s + one); P(823, 0, r) }
  P(823, 0, x[1])
}
static void c824(void) {
  unsigned char s = (unsigned char)3; one = 1;
  unsigned char x = (unsigned char)100;
  { double r = (double)(x -= s + one); P(824, 0, r) }
  P(824, 0, x)
}
static void c825(void) {
  unsigned long s = (unsigned long)0; one = 1;
  _Bool x = (_Bool)2147483647;
  { double r = (double)(x = s + one); P(825, 0, r) }
  P(825, 0, x)
  P(825, 0, (x) + 1)
  P(825, 0, sizeof(x))
}
static void c826(void) {
  double s = (double)7; one = 1;
  double y = (double)0x123456789ll, *x = &y;
  { double r = (double)(*x /= s + one); P(826, 0, r) }
  P(826, 0, *x)
}
static void c827(void) {
  unsigned long long s = (unsigned long long)-100; one = 1;
  struct { int p : 3; int f : 17; unsigned q : 2; } x = {1, (int)123456789, 1};
  { long long r = (long long)(x.f ^= s + one); P(827, 0, r) }
  P(827, 0, x.f)
  P(827, 0, x.p + x.q * 10)
  P(827, 0, ((int)x.f) + 1)
  P(827, 0, sizeof(x))
}
static void c828(void) {
  unsigned char s = (unsigned char)-0x123456789ll; one = 1;
  static unsigned long x; x = (unsigned long)0;
  { float r = (float)(x &= s); P(828, 0, r) }
  P(828, 0, x)
}
static void c829(void) {
  long long s = (long long)30000; one = 1;
  static short x; x = (short)-100;
  { unsigned char r = (unsigned char)(--x); P(829, 0, r) }
  P(829, 0, x)
}
static void c830(void) {
  float s = (float)2; one = 1;
  long y = (long)1, *x = &y;
  { float r = (float)(--*x); P(830, 0, r) }
  P(830, 0, *x)
}
static void c831(void) {
  short s = (short)200; one = 1;
  float y = (float)-0x123456789ll, *z = &y, **x = &z;
  { double r = (double)(**x += s + one); P(831, 0, r) }
  P(831, 0, **x)
}
static void c832(void) {
  int s = (int)30000; one = 1;
  struct { short c; struct { char h; char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (char)0x123456789ll;
  { int r = (int)(--x->n[idx(1)].f[one]); P(832, 0, r) }
  P(832, 0, y.n[1].f[1])
}
static void c833(void) {
  int s = (int)1; one = 1;
  struct { unsigned p : 3; unsigned f : 7; unsigned q : 2; } x = {1, (unsigned)20, 1};
  { double r = (double)(x.f *= s); P(833, 0, r) }
  P(833, 0, x.f)
  P(833, 0, x.p + x.q * 10)
}
static void c834(void) {
  unsigned s = (unsigned)3; one = 1;
  struct { short p : 3; short f : 9; unsigned q : 2; } x = {1, (short)1, 1};
  { unsigned r = (unsigned)(x.f <<= s); P(834, 0, r) }
  P(834, 0, x.f)
  P(834, 0, x.p + x.q * 10)
}
static void c835(void) {
  long s = (long)3; one = 1;
  unsigned long x[3] = {(unsigned long)70000, (unsigned long)70000, (unsigned long)70000};
  { int r = (int)(x[idx(1)] |= s); P(835, 0, r) }
  P(835, 0, x[1])
  P(835, 0, (x[1]) + 1)
  P(835, 0, sizeof(x[1]))
}
static void c836(void) {
  unsigned long s = (unsigned long)70000; one = 1;
  char y[3] = {(char)-100, (char)-100, (char)-100}, *x = y;
  { unsigned char r = (unsigned char)((x[idx(one)])++); P(836, 0, r) }
  P(836, 0, x[1])
  P(836, 0, (x[1]) + 1)
  P(836, 0, sizeof(x[1]))
}
static void c837(void) {
  unsigned char s = (unsigned char)2; one = 1;
  struct { short c; struct { char h; short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (short)-100;
  { unsigned char r = (unsigned char)(x->n[idx(1)].f[one] >>= s); P(837, 0, r) }
  P(837, 0, y.n[1].f[1])
}
static void c838(void) {
  _Bool s = (_Bool)-3; one = 1;
  struct { char c; short f; char e; } x = {1, (short)3, 2};
  { unsigned r = (unsigned)(x.f *= s); P(838, 0, r) }
  P(838, 0, x.f)
  P(838, 0, x.c + x.e)
}
static void c839(void) {
  unsigned s = (unsigned)3; one = 1;
  unsigned x[3] = {(unsigned)7, (unsigned)7, (unsigned)7};
  { int r = (int)(x[idx(1)] /= s); P(839, 0, r) }
  P(839, 0, x[1])
}
static void c840(void) {
  float s = (float)3; one = 1;
  unsigned long long y = (unsigned long long)1, *x = &y;
  { unsigned r = (unsigned)(*x /= s); P(840, 0, r) }
  P(840, 0, *x)
}
static void c841(void) {
  float s = (float)2; one = 1;
  int x[3] = {(int)5, (int)5, (int)5};
  { double r = (double)((x[idx(1)])--); P(841, 0, r) }
  P(841, 0, x[1])
}
static void c842(void) {
  unsigned char s = (unsigned char)127; one = 1;
  struct { char c; long long f; char e; } x = {1, (long long)-70000, 2};
  { unsigned char r = (unsigned char)(x.f += s); P(842, 0, r) }
  P(842, 0, x.f)
  P(842, 0, x.c + x.e)
}
static void c843(void) {
  unsigned char s = (unsigned char)0x123456789ll; one = 1;
  unsigned long y[4] = {(unsigned long)-129, (unsigned long)-129, (unsigned long)-129, 1}, *x = y;
  { double r = (double)(*x++ += s); P(843, 0, r) }
  P(843, 0, y[0])
  P(843, 0, x - y)
  P(843, 0, y[1])
  P(843, 0, (y[0]) + 1)
  P(843, 0, sizeof(y[0]))
}
static void c844(void) {
  float s = (float)-1; one = 1;
  static double x; x = (double)100;
  { double r = (double)((x)++); P(844, 0, r) }
  P(844, 0, x)
}
static void c845(void) {
  long long s = (long long)1; one = 1;
  long x[3] = {(long)123456789, (long)123456789, (long)123456789};
  { int r = (int)((x[idx(1)])++); P(845, 0, r) }
  P(845, 0, x[1])
}
static void c846(void) {
  float s = (float)-100; one = 1;
  struct { char c; float f; char e; } x = {1, (float)-129, 2};
  { double r = (double)(x.f += s * 1); P(846, 0, r) }
  P(846, 0, x.f)
  P(846, 0, x.c + x.e)
}
static void c847(void) {
  unsigned long s = (unsigned long)1; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)0x123456789ll, 1};
  { int r = (int)(x.f |= s); P(847, 0, r) }
  P(847, 0, x.f)
  P(847, 0, x.p + x.q * 10)
  P(847, 0, ((int)x.f) + 1)
  P(847, 0, sizeof(x))
}
static void c848(void) {
  float s = (float)2; one = 1;
  _Bool x[3] = {(_Bool)5, (_Bool)5, (_Bool)5};
  { int r = (int)((x[idx(1)])++); P(848, 0, r) }
  P(848, 0, x[1])
}
static void c849(void) {
  unsigned short s = (unsigned short)7; one = 1;
  int x[3] = {(int)0x123456789ll, (int)0x123456789ll, (int)0x123456789ll};
  { float r = (float)(--x[idx(1)]); P(849, 0, r) }
  P(849, 0, x[1])
}
static void c850(void) {
  float s = (float)2; one = 1;
  unsigned short y[3] = {(unsigned short)1, (unsigned short)1, (unsigned short)1}, *x = y;
  { double r = (double)((x[idx(one)])--); P(850, 0, r) }
  P(850, 0, x[1])
  P(850, 0, (x[1]) + 1)
  P(850, 0, sizeof(x[1]))
}
static void c851(void) {
  float s = (float)-129; one = 1;
  float y[4] = {(float)-70000, (float)-70000, (float)-70000, 1}, *x = y;
  { double r = (double)(*x++ = s * 1); P(851, 0, r) }
  P(851, 0, y[0])
  P(851, 0, x - y)
  P(851, 0, y[1])
}
static void c852(void) {
  int s = (int)2; one = 1;
  struct { int p : 3; int f : 5; unsigned q : 2; } x = {1, (int)5, 1};
  { float r = (float)(x.f = s); P(852, 0, r) }
  P(852, 0, x.f)
  P(852, 0, x.p + x.q * 10)
}
static void c853(void) {
  unsigned short s = (unsigned short)1; one = 1;
  struct { short c; struct { char h; unsigned f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned)-1;
  { unsigned r = (unsigned)((x->n[idx(1)].f[one])--); P(853, 0, r) }
  P(853, 0, y.n[1].f[1])
}
static void c854(void) {
  _Bool s = (_Bool)-129; one = 1;
  static unsigned x; x = (unsigned)30000;
  { int r = (int)(x -= s * 1); P(854, 0, r) }
  P(854, 0, x)
}
static void c855(void) {
  signed char s = (signed char)1; one = 1;
  unsigned long long y = (unsigned long long)200, *z = &y, **x = &z;
  { int r = (int)((**x)--); P(855, 0, r) }
  P(855, 0, **x)
}
static void c856(void) {
  double s = (double)3; one = 1;
  struct { short p : 3; short f : 9; unsigned q : 2; } x = {1, (short)1, 1};
  { unsigned r = (unsigned)(++x.f); P(856, 0, r) }
  P(856, 0, x.f)
  P(856, 0, x.p + x.q * 10)
}
static void c857(void) {
  double s = (double)3; one = 1;
  float y = (float)0, *x = &y;
  { double r = (double)(*x /= s * 1); P(857, 0, r) }
  P(857, 0, *x)
}
static void c858(void) {
  unsigned long s = (unsigned long)70000; one = 1;
  double y = (double)-1, *z = &y, **x = &z;
  { double r = (double)((**x)++); P(858, 0, r) }
  P(858, 0, **x)
}
static void c859(void) {
  unsigned s = (unsigned)1; one = 1;
  unsigned x[3] = {(unsigned)-100, (unsigned)-100, (unsigned)-100};
  { double r = (double)(x[idx(1)] = s + one); P(859, 0, r) }
  P(859, 0, x[1])
  P(859, 0, (x[1]) + 1)
  P(859, 0, sizeof(x[1]))
}
static void c860(void) {
  int s = (int)7; one = 1;
  short x = (short)123456789;
  { float r = (float)(x |= s); P(860, 0, r) }
  P(860, 0, x)
}
static void c861(void) {
  double s = (double)1; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)20, 1};
  { unsigned char r = (unsigned char)(x.f /= s); P(861, 0, r) }
  P(861, 0, x.f)
  P(861, 0, x.p + x.q * 10)
  P(861, 0, ((int)x.f) + 1)
  P(861, 0, sizeof(x))
}
static void c862(void) {
  char s = (char)100; one = 1;
  double x = (double)-70000;
  { double r = (double)(x /= s); P(862, 0, r) }
  P(862, 0, x)
  P(862, 0, (x) + 1)
  P(862, 0, sizeof(x))
}
static void c863(void) {
  float s = (float)3; one = 1;
  unsigned short y[4] = {(unsigned short)5, (unsigned short)5, (unsigned short)5, 1}, *x = y;
  { int r = (int)(--(*x++)); P(863, 0, r) }
  P(863, 0, y[0])
  P(863, 0, x - y)
  P(863, 0, y[1])
  P(863, 0, (y[0]) + 1)
  P(863, 0, sizeof(y[0]))
}
static void c864(void) {
  float s = (float)0; one = 1;
  float y[3] = {(float)1, (float)1, (float)1}, *x = y;
  { double r = (double)(x[idx(one)] -= s); P(864, 0, r) }
  P(864, 0, x[1])
}
static void c865(void) {
  long long s = (long long)3; one = 1;
  struct { char c; char f; char e; } x = {1, (char)100, 2};
  { double r = (double)(x.f <<= s); P(865, 0, r) }
  P(865, 0, x.f)
  P(865, 0, x.c + x.e)
  P(865, 0, (x.f) + 1)
  P(865, 0, sizeof(x.f))
}
static void c866(void) {
  _Bool s = (_Bool)-5; one = 1;
  struct { char c; int f; char e; } x = {1, (int)200, 2};
  { int r = (int)(x.f /= s); P(866, 0, r) }
  P(866, 0, x.f)
  P(866, 0, x.c + x.e)
}
static void c867(void) {
  short s = (short)-70000; one = 1;
  short y[4] = {(short)127, (short)127, (short)127, 1}, *x = y;
  { unsigned char r = (unsigned char)(*x++ += s * 1); P(867, 0, r) }
  P(867, 0, y[0])
  P(867, 0, x - y)
  P(867, 0, y[1])
}
static void c868(void) {
  long long s = (long long)5; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)3, 1};
  { int r = (int)(x.f *= s * 1); P(868, 0, r) }
  P(868, 0, x.f)
  P(868, 0, x.p + x.q * 10)
}
static void c869(void) {
  float s = (float)3; one = 1;
  unsigned short y[4] = {(unsigned short)1, (unsigned short)1, (unsigned short)1, 1}, *x = y;
  { int r = (int)(++(*x++)); P(869, 0, r) }
  P(869, 0, y[0])
  P(869, 0, x - y)
  P(869, 0, y[1])
}
static void c870(void) {
  double s = (double)2; one = 1;
  unsigned long y = (unsigned long)1, *z = &y, **x = &z;
  { double r = (double)(**x *= s); P(870, 0, r) }
  P(870, 0, **x)
}
static void c871(void) {
  double s = (double)3; one = 1;
  unsigned long long y[3] = {(unsigned long long)1, (unsigned long long)1, (unsigned long long)1}, *x = y;
  { float r = (float)((x[idx(one)])--); P(871, 0, r) }
  P(871, 0, x[1])
  P(871, 0, (x[1]) + 1)
  P(871, 0, sizeof(x[1]))
}
static void c872(void) {
  signed char s = (signed char)11; one = 1;
  double x = (double)3;
  { double r = (double)(x *= s + one); P(872, 0, r) }
  P(872, 0, x)
}
static void c873(void) {
  unsigned long s = (unsigned long)-1; one = 1;
  struct { char c; signed char f; char e; } x = {1, (signed char)-100, 2};
  { double r = (double)(x.f ^= s * 1); P(873, 0, r) }
  P(873, 0, x.f)
  P(873, 0, x.c + x.e)
  P(873, 0, (x.f) + 1)
  P(873, 0, sizeof(x.f))
}
static void c874(void) {
  unsigned long s = (unsigned long)2; one = 1;
  struct { short p : 3; short f : 9; unsigned q : 2; } x = {1, (short)5, 1};
  { long long r = (long long)(x.f <<= s); P(874, 0, r) }
  P(874, 0, x.f)
  P(874, 0, x.p + x.q * 10)
}
static void c875(void) {
  float s = (float)1; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)20, 1};
  { int r = (int)(x.f = s); P(875, 0, r) }
  P(875, 0, x.f)
  P(875, 0, x.p + x.q * 10)
}
static void c876(void) {
  unsigned s = (unsigned)3; one = 1;
  struct { char c; double f; char e; } x = {1, (double)-1, 2};
  { double r = (double)(x.f -= s); P(876, 0, r) }
  P(876, 0, x.f)
  P(876, 0, x.c + x.e)
}
static void c877(void) {
  double s = (double)1; one = 1;
  int y[4] = {(int)5, (int)5, (int)5, 1}, *x = y;
  { double r = (double)(*x++ *= s); P(877, 0, r) }
  P(877, 0, y[0])
  P(877, 0, x - y)
  P(877, 0, y[1])
}
static void c878(void) {
  signed char s = (signed char)2147483647; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)3, 1};
  { unsigned char r = (unsigned char)(x.f = s); P(878, 0, r) }
  P(878, 0, x.f)
  P(878, 0, x.p + x.q * 10)
}
static void c879(void) {
  long s = (long)0x123456789ll; one = 1;
  struct { char c; double f; char e; } x = {1, (double)-70000, 2};
  { double r = (double)((x.f)++); P(879, 0, r) }
  P(879, 0, x.f)
  P(879, 0, x.c + x.e)
  P(879, 0, (x.f) + 1)
  P(879, 0, sizeof(x.f))
}
static void c880(void) {
  signed char s = (signed char)100; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)70000, 1};
  { float r = (float)((x.f)--); P(880, 0, r) }
  P(880, 0, x.f)
  P(880, 0, x.p + x.q * 10)
}
static void c881(void) {
  unsigned long long s = (unsigned long long)100; one = 1;
  unsigned long y[4] = {(unsigned long)200, (unsigned long)200, (unsigned long)200, 1}, *x = y;
  { float r = (float)((*x++)++); P(881, 0, r) }
  P(881, 0, y[0])
  P(881, 0, x - y)
  P(881, 0, y[1])
}
static void c882(void) {
  float s = (float)2; one = 1;
  unsigned y[3] = {(unsigned)90, (unsigned)90, (unsigned)90}, *x = y;
  { unsigned r = (unsigned)(x[idx(one)] -= s); P(882, 0, r) }
  P(882, 0, x[1])
  P(882, 0, (x[1]) + 1)
  P(882, 0, sizeof(x[1]))
}
static void c883(void) {
  long s = (long)3; one = 1;
  unsigned long long x[3] = {(unsigned long long)100, (unsigned long long)100, (unsigned long long)100};
  { float r = (float)(x[idx(1)] <<= s); P(883, 0, r) }
  P(883, 0, x[1])
  P(883, 0, (x[1]) + 1)
  P(883, 0, sizeof(x[1]))
}
static void c884(void) {
  _Bool s = (_Bool)1; one = 1;
  _Bool y = (_Bool)2147483647, *z = &y, **x = &z;
  { unsigned r = (unsigned)(**x -= s); P(884, 0, r) }
  P(884, 0, **x)
  P(884, 0, (**x) + 1)
  P(884, 0, sizeof(**x))
}
static void c885(void) {
  unsigned long long s = (unsigned long long)100; one = 1;
  long y[4] = {(long)123456789, (long)123456789, (long)123456789, 1}, *x = y;
  { unsigned r = (unsigned)(*x++ /= s); P(885, 0, r) }
  P(885, 0, y[0])
  P(885, 0, x - y)
  P(885, 0, y[1])
}
static void c886(void) {
  unsigned s = (unsigned)-70000; one = 1;
  struct { short c; struct { char h; unsigned long long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned long long)-1;
  { double r = (double)((x->n[idx(1)].f[one])--); P(886, 0, r) }
  P(886, 0, y.n[1].f[1])
  P(886, 0, (y.n[1].f[1]) + 1)
  P(886, 0, sizeof(y.n[1].f[1]))
}
static void c887(void) {
  unsigned s = (unsigned)-0x123456789ll; one = 1;
  struct { unsigned p : 3; unsigned f : 7; unsigned q : 2; } x = {1, (unsigned)-100, 1};
  { double r = (double)((x.f)++); P(887, 0, r) }
  P(887, 0, x.f)
  P(887, 0, x.p + x.q * 10)
  P(887, 0, ((int)x.f) + 1)
  P(887, 0, sizeof(x))
}
static void c888(void) {
  int s = (int)7; one = 1;
  struct { char c; long f; char e; } x = {1, (long)7, 2};
  { double r = (double)(x.f /= s); P(888, 0, r) }
  P(888, 0, x.f)
  P(888, 0, x.c + x.e)
}
static void c889(void) {
  unsigned char s = (unsigned char)30000; one = 1;
  double y[4] = {(double)123456789, (double)123456789, (double)123456789, 1}, *x = y;
  { double r = (double)(*x++ += s * 1); P(889, 0, r) }
  P(889, 0, y[0])
  P(889, 0, x - y)
  P(889, 0, y[1])
}
static void c890(void) {
  double s = (double)1; one = 1;
  int y = (int)1, *x = &y;
  { long long r = (long long)(++*x); P(890, 0, r) }
  P(890, 0, *x)
}
static void c891(void) {
  unsigned s = (unsigned)30000; one = 1;
  struct { short c; struct { char h; char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (char)0;
  { int r = (int)(x->n[idx(1)].f[one] ^= s); P(891, 0, r) }
  P(891, 0, y.n[1].f[1])
}
static void c892(void) {
  unsigned s = (unsigned)-1; one = 1;
  unsigned long y = (unsigned long)-1, *z = &y, **x = &z;
  { double r = (double)(++**x); P(892, 0, r) }
  P(892, 0, **x)
}
static void c893(void) {
  int s = (int)-70000; one = 1;
  double y = (double)70000, *z = &y, **x = &z;
  { double r = (double)((**x)--); P(893, 0, r) }
  P(893, 0, **x)
}
static void c894(void) {
  _Bool s = (_Bool)200; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)-100, 1};
  { double r = (double)(x.f ^= s); P(894, 0, r) }
  P(894, 0, x.f)
  P(894, 0, x.p + x.q * 10)
  P(894, 0, ((int)x.f) + 1)
  P(894, 0, sizeof(x))
}
static void c895(void) {
  unsigned long long s = (unsigned long long)-70000; one = 1;
  struct { unsigned p : 3; _Bool f : 1; unsigned q : 2; } x = {1, (_Bool)0x123456789ll, 1};
  { int r = (int)(x.f = s); P(895, 0, r) }
  P(895, 0, x.f)
  P(895, 0, x.p + x.q * 10)
}
static void c896(void) {
  short s = (short)123456789; one = 1;
  struct { short c; struct { char h; signed char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (signed char)100;
  { float r = (float)(--x->n[idx(1)].f[one]); P(896, 0, r) }
  P(896, 0, y.n[1].f[1])
  P(896, 0, (y.n[1].f[1]) + 1)
  P(896, 0, sizeof(y.n[1].f[1]))
}
static void c897(void) {
  signed char s = (signed char)7; one = 1;
  struct { char c; double f; char e; } x = {1, (double)30000, 2};
  { double r = (double)(x.f += s + one); P(897, 0, r) }
  P(897, 0, x.f)
  P(897, 0, x.c + x.e)
}
static void c898(void) {
  unsigned long s = (unsigned long)0x123456789ll; one = 1;
  struct { short c; struct { char h; unsigned char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned char)200;
  { unsigned r = (unsigned)(x->n[idx(1)].f[one] |= s + one); P(898, 0, r) }
  P(898, 0, y.n[1].f[1])
  P(898, 0, (y.n[1].f[1]) + 1)
  P(898, 0, sizeof(y.n[1].f[1]))
}
static void c899(void) {
  double s = (double)30000; one = 1;
  double y[3] = {(double)-0x123456789ll, (double)-0x123456789ll, (double)-0x123456789ll}, *x = y;
  { double r = (double)(x[idx(one)] -= s); P(899, 0, r) }
  P(899, 0, x[1])
}
static void c900(void) {
  unsigned long long s = (unsigned long long)3; one = 1;
  _Bool y[4] = {(_Bool)30000, (_Bool)30000, (_Bool)30000, 1}, *x = y;
  { unsigned r = (unsigned)(*x++ &= s); P(900, 0, r) }
  P(900, 0, y[0])
  P(900, 0, x - y)
  P(900, 0, y[1])
}
static void c901(void) {
  unsigned s = (unsigned)1; one = 1;
  double y = (double)-70000, *x = &y;
  { double r = (double)((*x)--); P(901, 0, r) }
  P(901, 0, *x)
}
static void c902(void) {
  float s = (float)1; one = 1;
  struct { short c; struct { char h; unsigned f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned)20;
  { float r = (float)(x->n[idx(1)].f[one] = s); P(902, 0, r) }
  P(902, 0, y.n[1].f[1])
}
static void c903(void) {
  unsigned char s = (unsigned char)3; one = 1;
  static int x; x = (int)0x123456789ll;
  { long long r = (long long)(x += s + one); P(903, 0, r) }
  P(903, 0, x)
}
static void c904(void) {
  unsigned long long s = (unsigned long long)123456789; one = 1;
  unsigned short y[3] = {(unsigned short)3, (unsigned short)3, (unsigned short)3}, *x = y;
  { long long r = (long long)((x[idx(one)])--); P(904, 0, r) }
  P(904, 0, x[1])
}
static void c905(void) {
  signed char s = (signed char)0x123456789ll; one = 1;
  unsigned y[3] = {(unsigned)-1, (unsigned)-1, (unsigned)-1}, *x = y;
  { float r = (float)((x[idx(one)])++); P(905, 0, r) }
  P(905, 0, x[1])
  P(905, 0, (x[1]) + 1)
  P(905, 0, sizeof(x[1]))
}
static void c906(void) {
  unsigned short s = (unsigned short)-5; one = 1;
  unsigned long y[3] = {(unsigned long)-0x123456789ll, (unsigned long)-0x123456789ll, (unsigned long)-0x123456789ll}, *x = y;
  { float r = (float)(x[idx(one)] %= s); P(906, 0, r) }
  P(906, 0, x[1])
  P(906, 0, (x[1]) + 1)
  P(906, 0, sizeof(x[1]))
}
static void c907(void) {
  unsigned long long s = (unsigned long long)-70000; one = 1;
  unsigned long x[3] = {(unsigned long)3, (unsigned long)3, (unsigned long)3};
  { double r = (double)(x[idx(1)] -= s * 1); P(907, 0, r) }
  P(907, 0, x[1])
}
static void c908(void) {
  char s = (char)-70000; one = 1;
  struct { char c; _Bool f; char e; } x = {1, (_Bool)1, 2};
  { long long r = (long long)(++x.f); P(908, 0, r) }
  P(908, 0, x.f)
  P(908, 0, x.c + x.e)
}
static void c909(void) {
  double s = (double)1; one = 1;
  _Bool y = (_Bool)5, *x = &y;
  { double r = (double)(*x = s * 1); P(909, 0, r) }
  P(909, 0, *x)
}
static void c910(void) {
  long long s = (long long)-129; one = 1;
  float y = (float)2147483647, *x = &y;
  { double r = (double)((*x)++); P(910, 0, r) }
  P(910, 0, *x)
}
static void c911(void) {
  signed char s = (signed char)3; one = 1;
  struct { char c; float f; char e; } x = {1, (float)3, 2};
  { double r = (double)(x.f += s * 1); P(911, 0, r) }
  P(911, 0, x.f)
  P(911, 0, x.c + x.e)
  P(911, 0, (x.f) + 1)
  P(911, 0, sizeof(x.f))
}
static void c912(void) {
  char s = (char)-1; one = 1;
  static unsigned long long x; x = (unsigned long long)3;
  { float r = (float)(x += s * 1); P(912, 0, r) }
  P(912, 0, x)
}
static void c913(void) {
  short s = (short)2147483647; one = 1;
  signed char x[3] = {(signed char)200, (signed char)200, (signed char)200};
  { double r = (double)(++x[idx(1)]); P(913, 0, r) }
  P(913, 0, x[1])
  P(913, 0, (x[1]) + 1)
  P(913, 0, sizeof(x[1]))
}
static void c914(void) {
  double s = (double)3; one = 1;
  static long x; x = (long)20;
  { long long r = (long long)(x /= s); P(914, 0, r) }
  P(914, 0, x)
}
static void c915(void) {
  double s = (double)-129; one = 1;
  float y = (float)200, *z = &y, **x = &z;
  { double r = (double)(**x += s + one); P(915, 0, r) }
  P(915, 0, **x)
  P(915, 0, (**x) + 1)
  P(915, 0, sizeof(**x))
}
static void c916(void) {
  unsigned char s = (unsigned char)-0x123456789ll; one = 1;
  double x = (double)100;
  { double r = (double)(x += s * 1); P(916, 0, r) }
  P(916, 0, x)
}
static void c917(void) {
  signed char s = (signed char)7; one = 1;
  static unsigned long long x; x = (unsigned long long)-0x123456789ll;
  { unsigned char r = (unsigned char)(x += s + one); P(917, 0, r) }
  P(917, 0, x)
}
static void c918(void) {
  unsigned char s = (unsigned char)30000; one = 1;
  long x = (long)100;
  { long long r = (long long)(x ^= s * 1); P(918, 0, r) }
  P(918, 0, x)
}
static void c919(void) {
  double s = (double)-3; one = 1;
  struct { char c; float f; char e; } x = {1, (float)7, 2};
  { double r = (double)(x.f *= s); P(919, 0, r) }
  P(919, 0, x.f)
  P(919, 0, x.c + x.e)
  P(919, 0, (x.f) + 1)
  P(919, 0, sizeof(x.f))
}
static void c920(void) {
  double s = (double)100; one = 1;
  float x[3] = {(float)1, (float)1, (float)1};
  { double r = (double)(x[idx(1)] /= s); P(920, 0, r) }
  P(920, 0, x[1])
}
static void c921(void) {
  double s = (double)1; one = 1;
  unsigned char y[3] = {(unsigned char)1, (unsigned char)1, (unsigned char)1}, *x = y;
  { int r = (int)((x[idx(one)])++); P(921, 0, r) }
  P(921, 0, x[1])
}
static void c922(void) {
  unsigned long long s = (unsigned long long)-0x123456789ll; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)200, 1};
  { double r = (double)(x.f += s * 1); P(922, 0, r) }
  P(922, 0, x.f)
  P(922, 0, x.p + x.q * 10)
  P(922, 0, ((int)x.f) + 1)
  P(922, 0, sizeof(x))
}
static void c923(void) {
  int s = (int)3; one = 1;
  struct { int p : 3; int f : 5; unsigned q : 2; } x = {1, (int)5, 1};
  { float r = (float)((x.f)--); P(923, 0, r) }
  P(923, 0, x.f)
  P(923, 0, x.p + x.q * 10)
}
static void c924(void) {
  unsigned char s = (unsigned char)2147483647; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)2147483647, 1};
  { int r = (int)(x.f |= s); P(924, 0, r) }
  P(924, 0, x.f)
  P(924, 0, x.p + x.q * 10)
}
static void c925(void) {
  signed char s = (signed char)1; one = 1;
  char y[4] = {(char)0x123456789ll, (char)0x123456789ll, (char)0x123456789ll, 1}, *x = y;
  { unsigned r = (unsigned)(++(*x++)); P(925, 0, r) }
  P(925, 0, y[0])
  P(925, 0, x - y)
  P(925, 0, y[1])
}
static void c926(void) {
  long s = (long)-0x123456789ll; one = 1;
  signed char x[3] = {(signed char)2147483647, (signed char)2147483647, (signed char)2147483647};
  { unsigned r = (unsigned)(x[idx(1)] ^= s); P(926, 0, r) }
  P(926, 0, x[1])
  P(926, 0, (x[1]) + 1)
  P(926, 0, sizeof(x[1]))
}
static void c927(void) {
  long long s = (long long)11; one = 1;
  unsigned char x = (unsigned char)7;
  { double r = (double)(x *= s * 1); P(927, 0, r) }
  P(927, 0, x)
  P(927, 0, (x) + 1)
  P(927, 0, sizeof(x))
}
static void c928(void) {
  unsigned long long s = (unsigned long long)-0x123456789ll; one = 1;
  short x = (short)-0x123456789ll;
  { long long r = (long long)(x -= s * 1); P(928, 0, r) }
  P(928, 0, x)
}
static void c929(void) {
  _Bool s = (_Bool)-100; one = 1;
  struct { char c; double f; char e; } x = {1, (double)2147483647, 2};
  { double r = (double)(x.f += s + one); P(929, 0, r) }
  P(929, 0, x.f)
  P(929, 0, x.c + x.e)
  P(929, 0, (x.f) + 1)
  P(929, 0, sizeof(x.f))
}
static void c930(void) {
  char s = (char)127; one = 1;
  float y = (float)-100, *z = &y, **x = &z;
  { double r = (double)((**x)--); P(930, 0, r) }
  P(930, 0, **x)
}
static void c931(void) {
  long long s = (long long)100; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)-1, 1};
  { long long r = (long long)(x.f |= s); P(931, 0, r) }
  P(931, 0, x.f)
  P(931, 0, x.p + x.q * 10)
  P(931, 0, ((int)x.f) + 1)
  P(931, 0, sizeof(x))
}
static void c932(void) {
  unsigned long long s = (unsigned long long)3; one = 1;
  signed char x = (signed char)70000;
  { int r = (int)(x += s + one); P(932, 0, r) }
  P(932, 0, x)
}
static void c933(void) {
  unsigned short s = (unsigned short)-3; one = 1;
  float x[3] = {(float)7, (float)7, (float)7};
  { double r = (double)(x[idx(1)] *= s + one); P(933, 0, r) }
  P(933, 0, x[1])
}
static void c934(void) {
  char s = (char)0x123456789ll; one = 1;
  short x[3] = {(short)-1, (short)-1, (short)-1};
  { unsigned r = (unsigned)(x[idx(1)] = s * 1); P(934, 0, r) }
  P(934, 0, x[1])
}
static void c935(void) {
  long long s = (long long)1; one = 1;
  static unsigned x; x = (unsigned)123456789;
  { long long r = (long long)(--x); P(935, 0, r) }
  P(935, 0, x)
  P(935, 0, (x) + 1)
  P(935, 0, sizeof(x))
}
static void c936(void) {
  float s = (float)0; one = 1;
  double y[4] = {(double)70000, (double)70000, (double)70000, 1}, *x = y;
  { double r = (double)(*x++ += s * 1); P(936, 0, r) }
  P(936, 0, y[0])
  P(936, 0, x - y)
  P(936, 0, y[1])
  P(936, 0, (y[0]) + 1)
  P(936, 0, sizeof(y[0]))
}
static void c937(void) {
  float s = (float)0x123456789ll; one = 1;
  double y = (double)70000, *z = &y, **x = &z;
  { double r = (double)((**x)--); P(937, 0, r) }
  P(937, 0, **x)
}
static void c938(void) {
  long s = (long)-5; one = 1;
  double x = (double)-70000;
  { double r = (double)(x /= s); P(938, 0, r) }
  P(938, 0, x)
  P(938, 0, (x) + 1)
  P(938, 0, sizeof(x))
}
static void c939(void) {
  double s = (double)2; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)20, 1};
  { long long r = (long long)(x.f = s); P(939, 0, r) }
  P(939, 0, x.f)
  P(939, 0, x.p + x.q * 10)
}
static void c940(void) {
  unsigned char s = (unsigned char)100; one = 1;
  unsigned long y = (unsigned long)7, *x = &y;
  { float r = (float)(*x += s + one); P(940, 0, r) }
  P(940, 0, *x)
}
static void c941(void) {
  unsigned s = (unsigned)70000; one = 1;
  double y = (double)200, *x = &y;
  { double r = (double)(*x = s + one); P(941, 0, r) }
  P(941, 0, *x)
}
static void c942(void) {
  long s = (long)3; one = 1;
  _Bool y[3] = {(_Bool)7, (_Bool)7, (_Bool)7}, *x = y;
  { unsigned r = (unsigned)(x[idx(one)] &= s); P(942, 0, r) }
  P(942, 0, x[1])
}
static void c943(void) {
  float s = (float)2; one = 1;
  struct { short c; struct { char h; short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (short)1;
  { long long r = (long long)(x->n[idx(1)].f[one] *= s); P(943, 0, r) }
  P(943, 0, y.n[1].f[1])
}
static void c944(void) {
  signed char s = (signed char)200; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)-1, 1};
  { double r = (double)(++x.f); P(944, 0, r) }
  P(944, 0, x.f)
  P(944, 0, x.p + x.q * 10)
}
static void c945(void) {
  short s = (short)0; one = 1;
  short x[3] = {(short)200, (short)200, (short)200};
  { int r = (int)(++x[idx(1)]); P(945, 0, r) }
  P(945, 0, x[1])
}
static void c946(void) {
  float s = (float)3; one = 1;
  unsigned x[3] = {(unsigned)20, (unsigned)20, (unsigned)20};
  { long long r = (long long)(++x[idx(1)]); P(946, 0, r) }
  P(946, 0, x[1])
}
static void c947(void) {
  unsigned char s = (unsigned char)1; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)100, 1};
  { double r = (double)(x.f <<= s); P(947, 0, r) }
  P(947, 0, x.f)
  P(947, 0, x.p + x.q * 10)
}
static void c948(void) {
  double s = (double)1; one = 1;
  static char x; x = (char)5;
  { unsigned char r = (unsigned char)(x = s + one); P(948, 0, r) }
  P(948, 0, x)
}
static void c949(void) {
  long s = (long)-5; one = 1;
  struct { unsigned p : 3; unsigned f : 7; unsigned q : 2; } x = {1, (unsigned)7, 1};
  { unsigned r = (unsigned)(x.f /= s); P(949, 0, r) }
  P(949, 0, x.f)
  P(949, 0, x.p + x.q * 10)
}
static void c950(void) {
  unsigned long long s = (unsigned long long)1; one = 1;
  _Bool y[3] = {(_Bool)5, (_Bool)5, (_Bool)5}, *x = y;
  { unsigned r = (unsigned)(x[idx(one)] <<= s); P(950, 0, r) }
  P(950, 0, x[1])
}
static void c951(void) {
  _Bool s = (_Bool)-70000; one = 1;
  long long y[4] = {(long long)-70000, (long long)-70000, (long long)-70000, 1}, *x = y;
  { long long r = (long long)(++(*x++)); P(951, 0, r) }
  P(951, 0, y[0])
  P(951, 0, x - y)
  P(951, 0, y[1])
  P(951, 0, (y[0]) + 1)
  P(951, 0, sizeof(y[0]))
}
static void c952(void) {
  double s = (double)3; one = 1;
  static unsigned x; x = (unsigned)1;
  { float r = (float)(x += s * 1); P(952, 0, r) }
  P(952, 0, x)
  P(952, 0, (x) + 1)
  P(952, 0, sizeof(x))
}
static void c953(void) {
  long long s = (long long)-3; one = 1;
  unsigned short y[4] = {(unsigned short)100, (unsigned short)100, (unsigned short)100, 1}, *x = y;
  { double r = (double)(*x++ *= s + one); P(953, 0, r) }
  P(953, 0, y[0])
  P(953, 0, x - y)
  P(953, 0, y[1])
}
static void c954(void) {
  double s = (double)3; one = 1;
  _Bool y[4] = {(_Bool)90, (_Bool)90, (_Bool)90, 1}, *x = y;
  { double r = (double)(*x++ -= s * 1); P(954, 0, r) }
  P(954, 0, y[0])
  P(954, 0, x - y)
  P(954, 0, y[1])
}
static void c955(void) {
  float s = (float)1; one = 1;
  unsigned short x = (unsigned short)20;
  { unsigned char r = (unsigned char)(x /= s); P(955, 0, r) }
  P(955, 0, x)
  P(955, 0, (x) + 1)
  P(955, 0, sizeof(x))
}
static void c956(void) {
  float s = (float)2; one = 1;
  _Bool x = (_Bool)20;
  { unsigned r = (unsigned)(x = s); P(956, 0, r) }
  P(956, 0, x)
}
static void c957(void) {
  double s = (double)-5; one = 1;
  float y[3] = {(float)0, (float)0, (float)0}, *x = y;
  { double r = (double)(x[idx(one)] /= s * 1); P(957, 0, r) }
  P(957, 0, x[1])
  P(957, 0, (x[1]) + 1)
  P(957, 0, sizeof(x[1]))
}
static void c958(void) {
  double s = (double)3; one = 1;
  struct { short c; struct { char h; unsigned char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned char)1;
  { unsigned r = (unsigned)((x->n[idx(1)].f[one])--); P(958, 0, r) }
  P(958, 0, y.n[1].f[1])
}
static void c959(void) {
  long s = (long)-129; one = 1;
  double y[4] = {(double)-100, (double)-100, (double)-100, 1}, *x = y;
  { double r = (double)(*x++ += s * 1); P(959, 0, r) }
  P(959, 0, y[0])
  P(959, 0, x - y)
  P(959, 0, y[1])
}
static void c960(void) {
  long s = (long)7; one = 1;
  static float x; x = (float)100;
  { double r = (double)(++x); P(960, 0, r) }
  P(960, 0, x)
}
static void c961(void) {
  double s = (double)2; one = 1;
  struct { short c; struct { char h; signed char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (signed char)90;
  { long long r = (long long)(x->n[idx(1)].f[one] -= s); P(961, 0, r) }
  P(961, 0, y.n[1].f[1])
}
static void c962(void) {
  float s = (float)3; one = 1;
  signed char y[4] = {(signed char)5, (signed char)5, (signed char)5, 1}, *x = y;
  { long long r = (long long)(*x++ /= s + one); P(962, 0, r) }
  P(962, 0, y[0])
  P(962, 0, x - y)
  P(962, 0, y[1])
  P(962, 0, (y[0]) + 1)
  P(962, 0, sizeof(y[0]))
}
static void c963(void) {
  _Bool s = (_Bool)3; one = 1;
  unsigned long long x[3] = {(unsigned long long)1, (unsigned long long)1, (unsigned long long)1};
  { long long r = (long long)(++x[idx(1)]); P(963, 0, r) }
  P(963, 0, x[1])
}
static void c964(void) {
  _Bool s = (_Bool)-1; one = 1;
  int y[4] = {(int)-100, (int)-100, (int)-100, 1}, *x = y;
  { int r = (int)(*x++ |= s); P(964, 0, r) }
  P(964, 0, y[0])
  P(964, 0, x - y)
  P(964, 0, y[1])
}
static void c965(void) {
  int s = (int)2147483647; one = 1;
  long y = (long)-100, *z = &y, **x = &z;
  { unsigned char r = (unsigned char)((**x)--); P(965, 0, r) }
  P(965, 0, **x)
  P(965, 0, (**x) + 1)
  P(965, 0, sizeof(**x))
}
static void c966(void) {
  unsigned s = (unsigned)1; one = 1;
  long y = (long)70000, *z = &y, **x = &z;
  { long long r = (long long)((**x)++); P(966, 0, r) }
  P(966, 0, **x)
}
static void c967(void) {
  double s = (double)1; one = 1;
  unsigned char y = (unsigned char)1, *z = &y, **x = &z;
  { float r = (float)(**x *= s); P(967, 0, r) }
  P(967, 0, **x)
}
static void c968(void) {
  double s = (double)3; one = 1;
  struct { char c; int f; char e; } x = {1, (int)5, 2};
  { unsigned r = (unsigned)(--x.f); P(968, 0, r) }
  P(968, 0, x.f)
  P(968, 0, x.c + x.e)
}
static void c969(void) {
  double s = (double)1; one = 1;
  struct { int p : 3; int f : 17; unsigned q : 2; } x = {1, (int)90, 1};
  { unsigned char r = (unsigned char)(x.f -= s); P(969, 0, r) }
  P(969, 0, x.f)
  P(969, 0, x.p + x.q * 10)
}
static void c970(void) {
  unsigned char s = (unsigned char)100; one = 1;
  float x = (float)0x123456789ll;
  { double r = (double)(x /= s * 1); P(970, 0, r) }
  P(970, 0, x)
  P(970, 0, (x) + 1)
  P(970, 0, sizeof(x))
}
static void c971(void) {
  int s = (int)-129; one = 1;
  _Bool y = (_Bool)-129, *x = &y;
  { unsigned r = (unsigned)(*x = s); P(971, 0, r) }
  P(971, 0, *x)
}
static void c972(void) {
  long s = (long)11; one = 1;
  struct { char c; int f; char e; } x = {1, (int)7, 2};
  { int r = (int)(x.f *= s); P(972, 0, r) }
  P(972, 0, x.f)
  P(972, 0, x.c + x.e)
}
static void c973(void) {
  short s = (short)127; one = 1;
  char x[3] = {(char)30000, (char)30000, (char)30000};
  { float r = (float)((x[idx(1)])--); P(973, 0, r) }
  P(973, 0, x[1])
}
static void c974(void) {
  float s = (float)1; one = 1;
  static short x; x = (short)20;
  { int r = (int)(x /= s + one); P(974, 0, r) }
  P(974, 0, x)
}
static void c975(void) {
  unsigned long long s = (unsigned long long)2147483647; one = 1;
  unsigned x = (unsigned)0;
  { double r = (double)(x += s); P(975, 0, r) }
  P(975, 0, x)
  P(975, 0, (x) + 1)
  P(975, 0, sizeof(x))
}
static void c976(void) {
  double s = (double)1; one = 1;
  signed char y[4] = {(signed char)1, (signed char)1, (signed char)1, 1}, *x = y;
  { int r = (int)(*x++ += s); P(976, 0, r) }
  P(976, 0, y[0])
  P(976, 0, x - y)
  P(976, 0, y[1])
  P(976, 0, (y[0]) + 1)
  P(976, 0, sizeof(y[0]))
}
static void c977(void) {
  unsigned s = (unsigned)7; one = 1;
  struct { unsigned p : 3; unsigned f : 31; unsigned q : 2; } x = {1, (unsigned)1, 1};
  { unsigned r = (unsigned)(++x.f); P(977, 0, r) }
  P(977, 0, x.f)
  P(977, 0, x.p + x.q * 10)
  P(977, 0, ((int)x.f) + 1)
  P(977, 0, sizeof(x))
}
static void c978(void) {
  unsigned short s = (unsigned short)100; one = 1;
  static float x; x = (float)2147483647;
  { double r = (double)(x = s + one); P(978, 0, r) }
  P(978, 0, x)
}
static void c979(void) {
  long long s = (long long)7; one = 1;
  struct { short c; struct { char h; long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (long)-70000;
  { unsigned r = (unsigned)(x->n[idx(1)].f[one] &= s); P(979, 0, r) }
  P(979, 0, y.n[1].f[1])
}
static void c980(void) {
  int s = (int)3; one = 1;
  struct { char c; float f; char e; } x = {1, (float)-70000, 2};
  { double r = (double)(x.f = s * 1); P(980, 0, r) }
  P(980, 0, x.f)
  P(980, 0, x.c + x.e)
}
static void c981(void) {
  double s = (double)1; one = 1;
  long x[3] = {(long)20, (long)20, (long)20};
  { int r = (int)((x[idx(1)])--); P(981, 0, r) }
  P(981, 0, x[1])
}
static void c982(void) {
  short s = (short)100; one = 1;
  unsigned y[4] = {(unsigned)100, (unsigned)100, (unsigned)100, 1}, *x = y;
  { double r = (double)(*x++ |= s); P(982, 0, r) }
  P(982, 0, y[0])
  P(982, 0, x - y)
  P(982, 0, y[1])
}
static void c983(void) {
  float s = (float)3; one = 1;
  unsigned long long y[4] = {(unsigned long long)5, (unsigned long long)5, (unsigned long long)5, 1}, *x = y;
  { long long r = (long long)(--(*x++)); P(983, 0, r) }
  P(983, 0, y[0])
  P(983, 0, x - y)
  P(983, 0, y[1])
}
static void c984(void) {
  float s = (float)30000; one = 1;
  struct { char c; double f; char e; } x = {1, (double)-129, 2};
  { double r = (double)(x.f += s); P(984, 0, r) }
  P(984, 0, x.f)
  P(984, 0, x.c + x.e)
}
static void c985(void) {
  unsigned char s = (unsigned char)-100; one = 1;
  static unsigned char x; x = (unsigned char)0x123456789ll;
  { float r = (float)(x = s); P(985, 0, r) }
  P(985, 0, x)
  P(985, 0, (x) + 1)
  P(985, 0, sizeof(x))
}
static void c986(void) {
  unsigned short s = (unsigned short)3; one = 1;
  long y[3] = {(long)100, (long)100, (long)100}, *x = y;
  { double r = (double)(x[idx(one)] >>= s); P(986, 0, r) }
  P(986, 0, x[1])
  P(986, 0, (x[1]) + 1)
  P(986, 0, sizeof(x[1]))
}
static void c987(void) {
  unsigned long long s = (unsigned long long)-100; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)70000, 1};
  { double r = (double)(x.f -= s); P(987, 0, r) }
  P(987, 0, x.f)
  P(987, 0, x.p + x.q * 10)
}
static void c988(void) {
  float s = (float)1; one = 1;
  long y = (long)5, *z = &y, **x = &z;
  { unsigned char r = (unsigned char)(**x += s * 1); P(988, 0, r) }
  P(988, 0, **x)
  P(988, 0, (**x) + 1)
  P(988, 0, sizeof(**x))
}
static void c989(void) {
  unsigned s = (unsigned)100; one = 1;
  long long y = (long long)0x123456789ll, *z = &y, **x = &z;
  { unsigned char r = (unsigned char)(**x &= s); P(989, 0, r) }
  P(989, 0, **x)
}
static void c990(void) {
  int s = (int)3; one = 1;
  struct { unsigned p : 3; unsigned f : 7; unsigned q : 2; } x = {1, (unsigned)1, 1};
  { int r = (int)(x.f *= s); P(990, 0, r) }
  P(990, 0, x.f)
  P(990, 0, x.p + x.q * 10)
}
static void c991(void) {
  _Bool s = (_Bool)1; one = 1;
  signed char y = (signed char)100, *z = &y, **x = &z;
  { unsigned r = (unsigned)(**x <<= s); P(991, 0, r) }
  P(991, 0, **x)
}
static void c992(void) {
  float s = (float)1; one = 1;
  long y = (long)20, *z = &y, **x = &z;
  { double r = (double)(**x /= s); P(992, 0, r) }
  P(992, 0, **x)
}
static void c993(void) {
  float s = (float)3; one = 1;
  double x = (double)-1;
  { double r = (double)(x = s + one); P(993, 0, r) }
  P(993, 0, x)
  P(993, 0, (x) + 1)
  P(993, 0, sizeof(x))
}
static void c994(void) {
  short s = (short)-0x123456789ll; one = 1;
  float x = (float)70000;
  { double r = (double)(x += s + one); P(994, 0, r) }
  P(994, 0, x)
}
static void c995(void) {
  double s = (double)1; one = 1;
  short x[3] = {(short)5, (short)5, (short)5};
  { unsigned r = (unsigned)(x[idx(1)] *= s); P(995, 0, r) }
  P(995, 0, x[1])
}
static void c996(void) {
  float s = (float)1; one = 1;
  unsigned short x[3] = {(unsigned short)90, (unsigned short)90, (unsigned short)90};
  { unsigned r = (unsigned)(x[idx(1)] -= s); P(996, 0, r) }
  P(996, 0, x[1])
  P(996, 0, (x[1]) + 1)
  P(996, 0, sizeof(x[1]))
}
static void c997(void) {
  float s = (float)1; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)20, 1};
  { unsigned r = (unsigned)(x.f += s); P(997, 0, r) }
  P(997, 0, x.f)
  P(997, 0, x.p + x.q * 10)
  P(997, 0, ((int)x.f) + 1)
  P(997, 0, sizeof(x))
}
static void c998(void) {
  long long s = (long long)100; one = 1;
  static double x; x = (double)30000;
  { double r = (double)(x /= s); P(998, 0, r) }
  P(998, 0, x)
  P(998, 0, (x) + 1)
  P(998, 0, sizeof(x))
}
static void c999(void) {
  signed char s = (signed char)1; one = 1;
  unsigned long x = (unsigned long)-1;
  { long long r = (long long)(++x); P(999, 0, r) }
  P(999, 0, x)
}
static void c1000(void) {
  _Bool s = (_Bool)5; one = 1;
  struct { char c; long long f; char e; } x = {1, (long long)7, 2};
  { unsigned char r = (unsigned char)(x.f *= s * 1); P(1000, 0, r) }
  P(1000, 0, x.f)
  P(1000, 0, x.c + x.e)
}
static void c1001(void) {
  float s = (float)3; one = 1;
  long x = (long)20;
  { float r = (float)(x *= s + one); P(1001, 0, r) }
  P(1001, 0, x)
}
static void c1002(void) {
  signed char s = (signed char)2; one = 1;
  struct { int p : 3; int f : 5; unsigned q : 2; } x = {1, (int)-70000, 1};
  { unsigned r = (unsigned)(x.f >>= s); P(1002, 0, r) }
  P(1002, 0, x.f)
  P(1002, 0, x.p + x.q * 10)
  P(1002, 0, ((int)x.f) + 1)
  P(1002, 0, sizeof(x))
}
static void c1003(void) {
  float s = (float)3; one = 1;
  struct { char c; float f; char e; } x = {1, (float)-100, 2};
  { double r = (double)(x.f -= s * 1); P(1003, 0, r) }
  P(1003, 0, x.f)
  P(1003, 0, x.c + x.e)
  P(1003, 0, (x.f) + 1)
  P(1003, 0, sizeof(x.f))
}
static void c1004(void) {
  short s = (short)3; one = 1;
  int y = (int)7, *z = &y, **x = &z;
  { long long r = (long long)(**x ^= s); P(1004, 0, r) }
  P(1004, 0, **x)
  P(1004, 0, (**x) + 1)
  P(1004, 0, sizeof(**x))
}
static void c1005(void) {
  double s = (double)2; one = 1;
  unsigned short y = (unsigned short)1, *z = &y, **x = &z;
  { int r = (int)(++**x); P(1005, 0, r) }
  P(1005, 0, **x)
}
static void c1006(void) {
  float s = (float)2; one = 1;
  struct { short c; struct { char h; unsigned long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned long)5;
  { float r = (float)(x->n[idx(1)].f[one] *= s + one); P(1006, 0, r) }
  P(1006, 0, y.n[1].f[1])
}
static void c1007(void) {
  long s = (long)100; one = 1;
  struct { unsigned p : 3; unsigned f : 31; unsigned q : 2; } x = {1, (unsigned)-70000, 1};
  { double r = (double)(x.f ^= s + one); P(1007, 0, r) }
  P(1007, 0, x.f)
  P(1007, 0, x.p + x.q * 10)
}
static void c1008(void) {
  unsigned short s = (unsigned short)-129; one = 1;
  struct { unsigned p : 3; unsigned f : 7; unsigned q : 2; } x = {1, (unsigned)-1, 1};
  { double r = (double)(x.f = s); P(1008, 0, r) }
  P(1008, 0, x.f)
  P(1008, 0, x.p + x.q * 10)
}
static void c1009(void) {
  int s = (int)-70000; one = 1;
  long long x[3] = {(long long)127, (long long)127, (long long)127};
  { unsigned char r = (unsigned char)(x[idx(1)] = s * 1); P(1009, 0, r) }
  P(1009, 0, x[1])
}
static void c1010(void) {
  unsigned short s = (unsigned short)127; one = 1;
  static long x; x = (long)30000;
  { int r = (int)(x |= s); P(1010, 0, r) }
  P(1010, 0, x)
}
static void c1011(void) {
  float s = (float)2; one = 1;
  struct { short c; struct { char h; unsigned char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned char)1;
  { unsigned char r = (unsigned char)(x->n[idx(1)].f[one] += s); P(1011, 0, r) }
  P(1011, 0, y.n[1].f[1])
  P(1011, 0, (y.n[1].f[1]) + 1)
  P(1011, 0, sizeof(y.n[1].f[1]))
}
static void c1012(void) {
  float s = (float)2; one = 1;
  static unsigned x; x = (unsigned)5;
  { int r = (int)(x /= s * 1); P(1012, 0, r) }
  P(1012, 0, x)
  P(1012, 0, (x) + 1)
  P(1012, 0, sizeof(x))
}
static void c1013(void) {
  double s = (double)1; one = 1;
  char x = (char)5;
  { int r = (int)(x /= s); P(1013, 0, r) }
  P(1013, 0, x)
}
static void c1014(void) {
  double s = (double)3; one = 1;
  _Bool y = (_Bool)20, *z = &y, **x = &z;
  { float r = (float)(**x *= s); P(1014, 0, r) }
  P(1014, 0, **x)
  P(1014, 0, (**x) + 1)
  P(1014, 0, sizeof(**x))
}
static void c1015(void) {
  char s = (char)3; one = 1;
  signed char x = (signed char)100;
  { int r = (int)(x <<= s); P(1015, 0, r) }
  P(1015, 0, x)
}
static void c1016(void) {
  float s = (float)-100; one = 1;
  float y[3] = {(float)-1, (float)-1, (float)-1}, *x = y;
  { double r = (double)(x[idx(one)] = s + one); P(1016, 0, r) }
  P(1016, 0, x[1])
}
static void c1017(void) {
  long s = (long)-100; one = 1;
  unsigned long long y = (unsigned long long)0x123456789ll, *z = &y, **x = &z;
  { float r = (float)(**x ^= s * 1); P(1017, 0, r) }
  P(1017, 0, **x)
}
static void c1018(void) {
  double s = (double)3; one = 1;
  unsigned short x = (unsigned short)1;
  { int r = (int)(--x); P(1018, 0, r) }
  P(1018, 0, x)
}
static void c1019(void) {
  unsigned char s = (unsigned char)1; one = 1;
  struct { char c; double f; char e; } x = {1, (double)127, 2};
  { double r = (double)(x.f = s * 1); P(1019, 0, r) }
  P(1019, 0, x.f)
  P(1019, 0, x.c + x.e)
}
static void c1020(void) {
  float s = (float)3; one = 1;
  struct { short p : 3; short f : 9; unsigned q : 2; } x = {1, (short)1, 1};
  { double r = (double)(x.f = s * 1); P(1020, 0, r) }
  P(1020, 0, x.f)
  P(1020, 0, x.p + x.q * 10)
  P(1020, 0, ((int)x.f) + 1)
  P(1020, 0, sizeof(x))
}
static void c1021(void) {
  float s = (float)2; one = 1;
  struct { short c; struct { char h; long long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (long long)20;
  { unsigned char r = (unsigned char)((x->n[idx(1)].f[one])++); P(1021, 0, r) }
  P(1021, 0, y.n[1].f[1])
}
static void c1022(void) {
  double s = (double)1; one = 1;
  _Bool y = (_Bool)90, *z = &y, **x = &z;
  { long long r = (long long)(**x -= s); P(1022, 0, r) }
  P(1022, 0, **x)
}
static void c1023(void) {
  int s = (int)1; one = 1;
  long y = (long)123456789, *z = &y, **x = &z;
  { long long r = (long long)(**x &= s); P(1023, 0, r) }
  P(1023, 0, **x)
}
static void c1024(void) {
  unsigned long long s = (unsigned long long)127; one = 1;
  long y[3] = {(long)-70000, (long)-70000, (long)-70000}, *x = y;
  { unsigned r = (unsigned)(++x[idx(one)]); P(1024, 0, r) }
  P(1024, 0, x[1])
}
static void c1025(void) {
  unsigned short s = (unsigned short)0x123456789ll; one = 1;
  struct { int p : 3; int f : 17; unsigned q : 2; } x = {1, (int)0, 1};
  { int r = (int)(x.f += s + one); P(1025, 0, r) }
  P(1025, 0, x.f)
  P(1025, 0, x.p + x.q * 10)
}
static void c1026(void) {
  float s = (float)3; one = 1;
  _Bool y = (_Bool)20, *z = &y, **x = &z;
  { long long r = (long long)((**x)++); P(1026, 0, r) }
  P(1026, 0, **x)
}
static void c1027(void) {
  unsigned short s = (unsigned short)-5; one = 1;
  struct { char c; long long f; char e; } x = {1, (long long)-0x123456789ll, 2};
  { double r = (double)(x.f %= s); P(1027, 0, r) }
  P(1027, 0, x.f)
  P(1027, 0, x.c + x.e)
}
static void c1028(void) {
  _Bool s = (_Bool)127; one = 1;
  static double x; x = (double)100;
  { double r = (double)((x)--); P(1028, 0, r) }
  P(1028, 0, x)
}
static void c1029(void) {
  short s = (short)0; one = 1;
  double y[3] = {(double)-70000, (double)-70000, (double)-70000}, *x = y;
  { double r = (double)((x[idx(one)])++); P(1029, 0, r) }
  P(1029, 0, x[1])
}
static void c1030(void) {
  unsigned s = (unsigned)5; one = 1;
  struct { short c; struct { char h; unsigned short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned short)100;
  { double r = (double)(x->n[idx(1)].f[one] *= s + one); P(1030, 0, r) }
  P(1030, 0, y.n[1].f[1])
  P(1030, 0, (y.n[1].f[1]) + 1)
  P(1030, 0, sizeof(y.n[1].f[1]))
}
static void c1031(void) {
  double s = (double)2; one = 1;
  unsigned char y = (unsigned char)5, *z = &y, **x = &z;
  { unsigned char r = (unsigned char)((**x)++); P(1031, 0, r) }
  P(1031, 0, **x)
}
static void c1032(void) {
  float s = (float)1; one = 1;
  struct { short c; struct { char h; unsigned long long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned long long)5;
  { int r = (int)(--x->n[idx(1)].f[one]); P(1032, 0, r) }
  P(1032, 0, y.n[1].f[1])
}
static void c1033(void) {
  unsigned short s = (unsigned short)0x123456789ll; one = 1;
  struct { char c; char f; char e; } x = {1, (char)7, 2};
  { long long r = (long long)(--x.f); P(1033, 0, r) }
  P(1033, 0, x.f)
  P(1033, 0, x.c + x.e)
  P(1033, 0, (x.f) + 1)
  P(1033, 0, sizeof(x.f))
}
static void c1034(void) {
  unsigned s = (unsigned)70000; one = 1;
  static signed char x; x = (signed char)0x123456789ll;
  { unsigned char r = (unsigned char)(x |= s + one); P(1034, 0, r) }
  P(1034, 0, x)
}
static void c1035(void) {
  unsigned char s = (unsigned char)-100; one = 1;
  struct { short c; struct { char h; unsigned short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned short)7;
  { float r = (float)(++x->n[idx(1)].f[one]); P(1035, 0, r) }
  P(1035, 0, y.n[1].f[1])
}
static void c1036(void) {
  unsigned long s = (unsigned long)-100; one = 1;
  struct { char c; double f; char e; } x = {1, (double)3, 2};
  { double r = (double)(x.f += s); P(1036, 0, r) }
  P(1036, 0, x.f)
  P(1036, 0, x.c + x.e)
}
static void c1037(void) {
  unsigned long long s = (unsigned long long)-129; one = 1;
  unsigned long y[3] = {(unsigned long)123456789, (unsigned long)123456789, (unsigned long)123456789}, *x = y;
  { float r = (float)(x[idx(one)] -= s); P(1037, 0, r) }
  P(1037, 0, x[1])
}
static void c1038(void) {
  int s = (int)3; one = 1;
  struct { short c; struct { char h; short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (short)-129;
  { int r = (int)(x->n[idx(1)].f[one] >>= s); P(1038, 0, r) }
  P(1038, 0, y.n[1].f[1])
}
static void c1039(void) {
  double s = (double)3; one = 1;
  unsigned char y = (unsigned char)1, *z = &y, **x = &z;
  { unsigned r = (unsigned)((**x)++); P(1039, 0, r) }
  P(1039, 0, **x)
}
static void c1040(void) {
  double s = (double)3; one = 1;
  static short x; x = (short)20;
  { unsigned r = (unsigned)((x)--); P(1040, 0, r) }
  P(1040, 0, x)
}
static void c1041(void) {
  double s = (double)3; one = 1;
  _Bool y = (_Bool)90, *x = &y;
  { double r = (double)(*x -= s); P(1041, 0, r) }
  P(1041, 0, *x)
  P(1041, 0, (*x) + 1)
  P(1041, 0, sizeof(*x))
}
static void c1042(void) {
  float s = (float)30000; one = 1;
  struct { char c; float f; char e; } x = {1, (float)2147483647, 2};
  { double r = (double)((x.f)++); P(1042, 0, r) }
  P(1042, 0, x.f)
  P(1042, 0, x.c + x.e)
}
static void c1043(void) {
  unsigned s = (unsigned)127; one = 1;
  float y = (float)-70000, *z = &y, **x = &z;
  { double r = (double)(**x = s + one); P(1043, 0, r) }
  P(1043, 0, **x)
}
static void c1044(void) {
  unsigned char s = (unsigned char)2147483647; one = 1;
  unsigned y[3] = {(unsigned)0, (unsigned)0, (unsigned)0}, *x = y;
  { unsigned r = (unsigned)(x[idx(one)] += s); P(1044, 0, r) }
  P(1044, 0, x[1])
}
static void c1045(void) {
  char s = (char)-0x123456789ll; one = 1;
  unsigned short x = (unsigned short)-0x123456789ll;
  { double r = (double)(x += s + one); P(1045, 0, r) }
  P(1045, 0, x)
}
static void c1046(void) {
  unsigned short s = (unsigned short)-3; one = 1;
  struct { char c; double f; char e; } x = {1, (double)7, 2};
  { double r = (double)(x.f *= s); P(1046, 0, r) }
  P(1046, 0, x.f)
  P(1046, 0, x.c + x.e)
}
static void c1047(void) {
  long s = (long)0; one = 1;
  struct { int p : 3; int f : 17; unsigned q : 2; } x = {1, (int)123456789, 1};
  { float r = (float)(x.f ^= s); P(1047, 0, r) }
  P(1047, 0, x.f)
  P(1047, 0, x.p + x.q * 10)
  P(1047, 0, ((int)x.f) + 1)
  P(1047, 0, sizeof(x))
}
static void c1048(void) {
  long s = (long)30000; one = 1;
  struct { int p : 3; int f : 17; unsigned q : 2; } x = {1, (int)3, 1};
  { int r = (int)(x.f = s + one); P(1048, 0, r) }
  P(1048, 0, x.f)
  P(1048, 0, x.p + x.q * 10)
}
static void c1049(void) {
  short s = (short)3; one = 1;
  long long x[3] = {(long long)123456789, (long long)123456789, (long long)123456789};
  { float r = (float)(x[idx(1)] %= s); P(1049, 0, r) }
  P(1049, 0, x[1])
}
static void c1050(void) {
  unsigned s = (unsigned)3; one = 1;
  long y = (long)-129, *x = &y;
  { int r = (int)(*x >>= s); P(1050, 0, r) }
  P(1050, 0, *x)
  P(1050, 0, (*x) + 1)
  P(1050, 0, sizeof(*x))
}
static void c1051(void) {
  char s = (char)-129; one = 1;
  unsigned y = (unsigned)2147483647, *z = &y, **x = &z;
  { int r = (int)(**x = s); P(1051, 0, r) }
  P(1051, 0, **x)
}
static void c1052(void) {
  unsigned char s = (unsigned char)30000; one = 1;
  unsigned long x[3] = {(unsigned long)123456789, (unsigned long)123456789, (unsigned long)123456789};
  { double r = (double)(x[idx(1)] += s); P(1052, 0, r) }
  P(1052, 0, x[1])
}
static void c1053(void) {
  unsigned s = (unsigned)3; one = 1;
  static unsigned char x; x = (unsigned char)-129;
  { long long r = (long long)(x ^= s); P(1053, 0, r) }
  P(1053, 0, x)
}
static void c1054(void) {
  double s = (double)2; one = 1;
  static unsigned long x; x = (unsigned long)1;
  { double r = (double)((x)--); P(1054, 0, r) }
  P(1054, 0, x)
  P(1054, 0, (x) + 1)
  P(1054, 0, sizeof(x))
}
static void c1055(void) {
  unsigned char s = (unsigned char)200; one = 1;
  struct { char c; double f; char e; } x = {1, (double)3, 2};
  { double r = (double)(x.f += s); P(1055, 0, r) }
  P(1055, 0, x.f)
  P(1055, 0, x.c + x.e)
}
static void c1056(void) {
  short s = (short)100; one = 1;
  struct { unsigned p : 3; unsigned f : 31; unsigned q : 2; } x = {1, (unsigned)7, 1};
  { unsigned char r = (unsigned char)((x.f)++); P(1056, 0, r) }
  P(1056, 0, x.f)
  P(1056, 0, x.p + x.q * 10)
}
static void c1057(void) {
  unsigned char s = (unsigned char)0x123456789ll; one = 1;
  struct { short c; struct { char h; unsigned long long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned long long)7;
  { double r = (double)(x->n[idx(1)].f[one] |= s * 1); P(1057, 0, r) }
  P(1057, 0, y.n[1].f[1])
  P(1057, 0, (y.n[1].f[1]) + 1)
  P(1057, 0, sizeof(y.n[1].f[1]))
}
static void c1058(void) {
  long long s = (long long)123456789; one = 1;
  long long y = (long long)100, *z = &y, **x = &z;
  { float r = (float)(--**x); P(1058, 0, r) }
  P(1058, 0, **x)
}
static void c1059(void) {
  unsigned short s = (unsigned short)1; one = 1;
  short x = (short)-129;
  { unsigned char r = (unsigned char)(x -= s + one); P(1059, 0, r) }
  P(1059, 0, x)
}
static void c1060(void) {
  _Bool s = (_Bool)-100; one = 1;
  long long y = (long long)123456789, *z = &y, **x = &z;
  { float r = (float)(**x = s + one); P(1060, 0, r) }
  P(1060, 0, **x)
}
static void c1061(void) {
  float s = (float)3; one = 1;
  int y = (int)20, *z = &y, **x = &z;
  { double r = (double)(++**x); P(1061, 0, r) }
  P(1061, 0, **x)
}
static void c1062(void) {
  char s = (char)-100; one = 1;
  double y[4] = {(double)-70000, (double)-70000, (double)-70000, 1}, *x = y;
  { double r = (double)(*x++ += s); P(1062, 0, r) }
  P(1062, 0, y[0])
  P(1062, 0, x - y)
  P(1062, 0, y[1])
}
static void c1063(void) {
  char s = (char)-70000; one = 1;
  float x = (float)70000;
  { double r = (double)((x)++); P(1063, 0, r) }
  P(1063, 0, x)
}
static void c1064(void) {
  unsigned long long s = (unsigned long long)3; one = 1;
  short y[3] = {(short)123456789, (short)123456789, (short)123456789}, *x = y;
  { double r = (double)((x[idx(one)])++); P(1064, 0, r) }
  P(1064, 0, x[1])
}
static void c1065(void) {
  float s = (float)2147483647; one = 1;
  static float x; x = (float)0x123456789ll;
  { double r = (double)(x += s * 1); P(1065, 0, r) }
  P(1065, 0, x)
}
static void c1066(void) {
  float s = (float)2; one = 1;
  unsigned long y = (unsigned long)5, *z = &y, **x = &z;
  { long long r = (long long)((**x)--); P(1066, 0, r) }
  P(1066, 0, **x)
}
static void c1067(void) {
  unsigned long s = (unsigned long)2147483647; one = 1;
  struct { char c; signed char f; char e; } x = {1, (signed char)0, 2};
  { long long r = (long long)(x.f += s + one); P(1067, 0, r) }
  P(1067, 0, x.f)
  P(1067, 0, x.c + x.e)
}
static void c1068(void) {
  unsigned long long s = (unsigned long long)200; one = 1;
  static unsigned short x; x = (unsigned short)3;
  { unsigned r = (unsigned)(x &= s); P(1068, 0, r) }
  P(1068, 0, x)
}
static void c1069(void) {
  unsigned short s = (unsigned short)0; one = 1;
  float y[3] = {(float)-70000, (float)-70000, (float)-70000}, *x = y;
  { double r = (double)(x[idx(one)] = s * 1); P(1069, 0, r) }
  P(1069, 0, x[1])
  P(1069, 0, (x[1]) + 1)
  P(1069, 0, sizeof(x[1]))
}
static void c1070(void) {
  double s = (double)0; one = 1;
  float y[3] = {(float)2147483647, (float)2147483647, (float)2147483647}, *x = y;
  { double r = (double)(--x[idx(one)]); P(1070, 0, r) }
  P(1070, 0, x[1])
}
static void c1071(void) {
  char s = (char)200; one = 1;
  struct { char c; double f; char e; } x = {1, (double)2147483647, 2};
  { double r = (double)(x.f += s); P(1071, 0, r) }
  P(1071, 0, x.f)
  P(1071, 0, x.c + x.e)
  P(1071, 0, (x.f) + 1)
  P(1071, 0, sizeof(x.f))
}
static void c1072(void) {
  unsigned s = (unsigned)-1; one = 1;
  _Bool y = (_Bool)0x123456789ll, *z = &y, **x = &z;
  { float r = (float)(**x &= s); P(1072, 0, r) }
  P(1072, 0, **x)
}
static void c1073(void) {
  double s = (double)127; one = 1;
  struct { char c; float f; char e; } x = {1, (float)7, 2};
  { double r = (double)(x.f += s); P(1073, 0, r) }
  P(1073, 0, x.f)
  P(1073, 0, x.c + x.e)
  P(1073, 0, (x.f) + 1)
  P(1073, 0, sizeof(x.f))
}
static void c1074(void) {
  int s = (int)-5; one = 1;
  struct { short c; struct { char h; unsigned short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned short)7;
  { int r = (int)(x->n[idx(1)].f[one] %= s); P(1074, 0, r) }
  P(1074, 0, y.n[1].f[1])
  P(1074, 0, (y.n[1].f[1]) + 1)
  P(1074, 0, sizeof(y.n[1].f[1]))
}
static void c1075(void) {
  int s = (int)1; one = 1;
  long long x[3] = {(long long)-129, (long long)-129, (long long)-129};
  { int r = (int)((x[idx(1)])++); P(1075, 0, r) }
  P(1075, 0, x[1])
}
static void c1076(void) {
  unsigned short s = (unsigned short)123456789; one = 1;
  double x = (double)123456789;
  { double r = (double)(x = s); P(1076, 0, r) }
  P(1076, 0, x)
}
static void c1077(void) {
  unsigned s = (unsigned)3; one = 1;
  struct { short c; struct { char h; double f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (double)7;
  { double r = (double)(x->n[idx(1)].f[one] = s * 1); P(1077, 0, r) }
  P(1077, 0, y.n[1].f[1])
}
static void c1078(void) {
  unsigned long s = (unsigned long)7; one = 1;
  _Bool y[3] = {(_Bool)3, (_Bool)3, (_Bool)3}, *x = y;
  { unsigned r = (unsigned)(x[idx(one)] += s + one); P(1078, 0, r) }
  P(1078, 0, x[1])
}
static void c1079(void) {
  signed char s = (signed char)-129; one = 1;
  struct { short p : 3; short f : 9; unsigned q : 2; } x = {1, (short)-1, 1};
  { unsigned r = (unsigned)(x.f ^= s * 1); P(1079, 0, r) }
  P(1079, 0, x.f)
  P(1079, 0, x.p + x.q * 10)
  P(1079, 0, ((int)x.f) + 1)
  P(1079, 0, sizeof(x))
}
static void c1080(void) {
  char s = (char)5; one = 1;
  unsigned char x = (unsigned char)7;
  { unsigned char r = (unsigned char)(x *= s * 1); P(1080, 0, r) }
  P(1080, 0, x)
}
static void c1081(void) {
  float s = (float)3; one = 1;
  struct { char c; unsigned short f; char e; } x = {1, (unsigned short)5, 2};
  { unsigned r = (unsigned)(++x.f); P(1081, 0, r) }
  P(1081, 0, x.f)
  P(1081, 0, x.c + x.e)
  P(1081, 0, (x.f) + 1)
  P(1081, 0, sizeof(x.f))
}
static void c1082(void) {
  int s = (int)2147483647; one = 1;
  unsigned char x[3] = {(unsigned char)0x123456789ll, (unsigned char)0x123456789ll, (unsigned char)0x123456789ll};
  { float r = (float)(x[idx(1)] ^= s * 1); P(1082, 0, r) }
  P(1082, 0, x[1])
}
static void c1083(void) {
  unsigned short s = (unsigned short)100; one = 1;
  char y = (char)70000, *z = &y, **x = &z;
  { long long r = (long long)(--**x); P(1083, 0, r) }
  P(1083, 0, **x)
}
static void c1084(void) {
  double s = (double)3; one = 1;
  struct { short c; struct { char h; float f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (float)-1;
  { double r = (double)(--x->n[idx(1)].f[one]); P(1084, 0, r) }
  P(1084, 0, y.n[1].f[1])
}
static void c1085(void) {
  int s = (int)2; one = 1;
  struct { unsigned p : 3; _Bool f : 1; unsigned q : 2; } x = {1, (_Bool)1, 1};
  { double r = (double)(x.f *= s); P(1085, 0, r) }
  P(1085, 0, x.f)
  P(1085, 0, x.p + x.q * 10)
}
static void c1086(void) {
  _Bool s = (_Bool)-100; one = 1;
  struct { unsigned p : 3; _Bool f : 1; unsigned q : 2; } x = {1, (_Bool)-1, 1};
  { long long r = (long long)(x.f = s * 1); P(1086, 0, r) }
  P(1086, 0, x.f)
  P(1086, 0, x.p + x.q * 10)
}
static void c1087(void) {
  unsigned long long s = (unsigned long long)3; one = 1;
  double y = (double)7, *x = &y;
  { double r = (double)(--*x); P(1087, 0, r) }
  P(1087, 0, *x)
  P(1087, 0, (*x) + 1)
  P(1087, 0, sizeof(*x))
}
static void c1088(void) {
  unsigned short s = (unsigned short)100; one = 1;
  double y[3] = {(double)0, (double)0, (double)0}, *x = y;
  { double r = (double)(x[idx(one)] /= s); P(1088, 0, r) }
  P(1088, 0, x[1])
}
static void c1089(void) {
  double s = (double)2; one = 1;
  unsigned short y = (unsigned short)20, *z = &y, **x = &z;
  { long long r = (long long)((**x)--); P(1089, 0, r) }
  P(1089, 0, **x)
}
static void c1090(void) {
  unsigned s = (unsigned)0; one = 1;
  long y = (long)200, *z = &y, **x = &z;
  { long long r = (long long)(**x |= s); P(1090, 0, r) }
  P(1090, 0, **x)
  P(1090, 0, (**x) + 1)
  P(1090, 0, sizeof(**x))
}
static void c1091(void) {
  float s = (float)3; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)20, 1};
  { int r = (int)(x.f /= s); P(1091, 0, r) }
  P(1091, 0, x.f)
  P(1091, 0, x.p + x.q * 10)
  P(1091, 0, ((int)x.f) + 1)
  P(1091, 0, sizeof(x))
}
static void c1092(void) {
  unsigned short s = (unsigned short)2; one = 1;
  struct { short c; struct { char h; unsigned long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned long)-129;
  { int r = (int)(x->n[idx(1)].f[one] >>= s); P(1092, 0, r) }
  P(1092, 0, y.n[1].f[1])
}
static void c1093(void) {
  double s = (double)1; one = 1;
  char y = (char)1, *x = &y;
  { int r = (int)(*x += s * 1); P(1093, 0, r) }
  P(1093, 0, *x)
}
static void c1094(void) {
  float s = (float)100; one = 1;
  float y = (float)-129, *z = &y, **x = &z;
  { double r = (double)(**x -= s); P(1094, 0, r) }
  P(1094, 0, **x)
}
static void c1095(void) {
  _Bool s = (_Bool)100; one = 1;
  unsigned long long y[3] = {(unsigned long long)2147483647, (unsigned long long)2147483647, (unsigned long long)2147483647}, *x = y;
  { int r = (int)((x[idx(one)])++); P(1095, 0, r) }
  P(1095, 0, x[1])
}
static void c1096(void) {
  float s = (float)3; one = 1;
  struct { int p : 3; int f : 17; unsigned q : 2; } x = {1, (int)20, 1};
  { double r = (double)(++x.f); P(1096, 0, r) }
  P(1096, 0, x.f)
  P(1096, 0, x.p + x.q * 10)
}
static void c1097(void) {
  unsigned s = (unsigned)-70000; one = 1;
  struct { char c; double f; char e; } x = {1, (double)-0x123456789ll, 2};
  { double r = (double)(x.f = s); P(1097, 0, r) }
  P(1097, 0, x.f)
  P(1097, 0, x.c + x.e)
}
static void c1098(void) {
  unsigned s = (unsigned)200; one = 1;
  unsigned x = (unsigned)-70000;
  { unsigned r = (unsigned)(x += s); P(1098, 0, r) }
  P(1098, 0, x)
}
static void c1099(void) {
  short s = (short)1; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)30000, 1};
  { long long r = (long long)(x.f &= s); P(1099, 0, r) }
  P(1099, 0, x.f)
  P(1099, 0, x.p + x.q * 10)
}
static void c1100(void) {
  _Bool s = (_Bool)127; one = 1;
  signed char y[4] = {(signed char)100, (signed char)100, (signed char)100, 1}, *x = y;
  { float r = (float)((*x++)--); P(1100, 0, r) }
  P(1100, 0, y[0])
  P(1100, 0, x - y)
  P(1100, 0, y[1])
}
static void c1101(void) {
  double s = (double)1; one = 1;
  unsigned short x = (unsigned short)20;
  { unsigned char r = (unsigned char)((x)--); P(1101, 0, r) }
  P(1101, 0, x)
}
static void c1102(void) {
  long long s = (long long)1; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)0, 1};
  { unsigned char r = (unsigned char)(x.f ^= s); P(1102, 0, r) }
  P(1102, 0, x.f)
  P(1102, 0, x.p + x.q * 10)
}
static void c1103(void) {
  short s = (short)100; one = 1;
  _Bool x = (_Bool)127;
  { unsigned char r = (unsigned char)(x += s + one); P(1103, 0, r) }
  P(1103, 0, x)
}
static void c1104(void) {
  double s = (double)2; one = 1;
  signed char x[3] = {(signed char)1, (signed char)1, (signed char)1};
  { long long r = (long long)(x[idx(1)] = s * 1); P(1104, 0, r) }
  P(1104, 0, x[1])
}
static void c1105(void) {
  double s = (double)3; one = 1;
  double y = (double)1, *x = &y;
  { double r = (double)(--*x); P(1105, 0, r) }
  P(1105, 0, *x)
}
static void c1106(void) {
  double s = (double)2; one = 1;
  struct { char c; unsigned long f; char e; } x = {1, (unsigned long)20, 2};
  { long long r = (long long)(++x.f); P(1106, 0, r) }
  P(1106, 0, x.f)
  P(1106, 0, x.c + x.e)
}
static void c1107(void) {
  unsigned long s = (unsigned long)3; one = 1;
  static long long x; x = (long long)100;
  { long long r = (long long)(x ^= s); P(1107, 0, r) }
  P(1107, 0, x)
  P(1107, 0, (x) + 1)
  P(1107, 0, sizeof(x))
}
static void c1108(void) {
  long long s = (long long)1; one = 1;
  long long x = (long long)127;
  { unsigned r = (unsigned)(x |= s); P(1108, 0, r) }
  P(1108, 0, x)
}
static void c1109(void) {
  long long s = (long long)127; one = 1;
  struct { short c; struct { char h; unsigned f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned)7;
  { int r = (int)((x->n[idx(1)].f[one])--); P(1109, 0, r) }
  P(1109, 0, y.n[1].f[1])
}
static void c1110(void) {
  unsigned char s = (unsigned char)127; one = 1;
  struct { char c; float f; char e; } x = {1, (float)-0x123456789ll, 2};
  { double r = (double)(x.f += s); P(1110, 0, r) }
  P(1110, 0, x.f)
  P(1110, 0, x.c + x.e)
}
static void c1111(void) {
  double s = (double)3; one = 1;
  long long x = (long long)5;
  { int r = (int)((x)--); P(1111, 0, r) }
  P(1111, 0, x)
}
static void c1112(void) {
  float s = (float)70000; one = 1;
  struct { char c; double f; char e; } x = {1, (double)123456789, 2};
  { double r = (double)((x.f)++); P(1112, 0, r) }
  P(1112, 0, x.f)
  P(1112, 0, x.c + x.e)
}
static void c1113(void) {
  float s = (float)1; one = 1;
  int y = (int)5, *z = &y, **x = &z;
  { long long r = (long long)(--**x); P(1113, 0, r) }
  P(1113, 0, **x)
}
static void c1114(void) {
  float s = (float)127; one = 1;
  struct { char c; float f; char e; } x = {1, (float)0, 2};
  { double r = (double)((x.f)--); P(1114, 0, r) }
  P(1114, 0, x.f)
  P(1114, 0, x.c + x.e)
  P(1114, 0, (x.f) + 1)
  P(1114, 0, sizeof(x.f))
}
static void c1115(void) {
  float s = (float)2; one = 1;
  unsigned char y = (unsigned char)5, *z = &y, **x = &z;
  { int r = (int)(**x /= s + one); P(1115, 0, r) }
  P(1115, 0, **x)
}
static void c1116(void) {
  float s = (float)2; one = 1;
  static unsigned char x; x = (unsigned char)1;
  { double r = (double)((x)--); P(1116, 0, r) }
  P(1116, 0, x)
}
static void c1117(void) {
  float s = (float)-0x123456789ll; one = 1;
  struct { short c; struct { char h; float f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (float)1;
  { double r = (double)(x->n[idx(1)].f[one] += s + one); P(1117, 0, r) }
  P(1117, 0, y.n[1].f[1])
  P(1117, 0, (y.n[1].f[1]) + 1)
  P(1117, 0, sizeof(y.n[1].f[1]))
}
static void c1118(void) {
  double s = (double)3; one = 1;
  struct { char c; _Bool f; char e; } x = {1, (_Bool)1, 2};
  { unsigned r = (unsigned)(++x.f); P(1118, 0, r) }
  P(1118, 0, x.f)
  P(1118, 0, x.c + x.e)
  P(1118, 0, (x.f) + 1)
  P(1118, 0, sizeof(x.f))
}
static void c1119(void) {
  int s = (int)2; one = 1;
  _Bool y[4] = {(_Bool)-129, (_Bool)-129, (_Bool)-129, 1}, *x = y;
  { float r = (float)(*x++ >>= s); P(1119, 0, r) }
  P(1119, 0, y[0])
  P(1119, 0, x - y)
  P(1119, 0, y[1])
  P(1119, 0, (y[0]) + 1)
  P(1119, 0, sizeof(y[0]))
}
static void c1120(void) {
  double s = (double)1; one = 1;
  _Bool x[3] = {(_Bool)1, (_Bool)1, (_Bool)1};
  { unsigned char r = (unsigned char)(x[idx(1)] += s); P(1120, 0, r) }
  P(1120, 0, x[1])
}
static void c1121(void) {
  unsigned short s = (unsigned short)30000; one = 1;
  unsigned short y[3] = {(unsigned short)1, (unsigned short)1, (unsigned short)1}, *x = y;
  { unsigned r = (unsigned)((x[idx(one)])--); P(1121, 0, r) }
  P(1121, 0, x[1])
}
static void c1122(void) {
  long long s = (long long)7; one = 1;
  double x[3] = {(double)-100, (double)-100, (double)-100};
  { double r = (double)(x[idx(1)] += s); P(1122, 0, r) }
  P(1122, 0, x[1])
}
static void c1123(void) {
  float s = (float)1; one = 1;
  short y = (short)5, *x = &y;
  { unsigned char r = (unsigned char)(--*x); P(1123, 0, r) }
  P(1123, 0, *x)
}
static void c1124(void) {
  double s = (double)2; one = 1;
  static int x; x = (int)90;
  { int r = (int)(x -= s * 1); P(1124, 0, r) }
  P(1124, 0, x)
}
static void c1125(void) {
  unsigned char s = (unsigned char)100; one = 1;
  float y[4] = {(float)-1, (float)-1, (float)-1, 1}, *x = y;
  { double r = (double)(*x++ /= s + one); P(1125, 0, r) }
  P(1125, 0, y[0])
  P(1125, 0, x - y)
  P(1125, 0, y[1])
}
static void c1126(void) {
  int s = (int)7; one = 1;
  struct { short p : 3; short f : 9; unsigned q : 2; } x = {1, (short)-1, 1};
  { long long r = (long long)(--x.f); P(1126, 0, r) }
  P(1126, 0, x.f)
  P(1126, 0, x.p + x.q * 10)
}
static void c1127(void) {
  float s = (float)1; one = 1;
  struct { short c; struct { char h; unsigned char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned char)1;
  { int r = (int)(x->n[idx(1)].f[one] += s); P(1127, 0, r) }
  P(1127, 0, y.n[1].f[1])
  P(1127, 0, (y.n[1].f[1]) + 1)
  P(1127, 0, sizeof(y.n[1].f[1]))
}
static void c1128(void) {
  float s = (float)3; one = 1;
  unsigned long long y[4] = {(unsigned long long)1, (unsigned long long)1, (unsigned long long)1, 1}, *x = y;
  { float r = (float)((*x++)--); P(1128, 0, r) }
  P(1128, 0, y[0])
  P(1128, 0, x - y)
  P(1128, 0, y[1])
}
static void c1129(void) {
  float s = (float)3; one = 1;
  unsigned short y = (unsigned short)1, *x = &y;
  { float r = (float)((*x)++); P(1129, 0, r) }
  P(1129, 0, *x)
}
static void c1130(void) {
  float s = (float)2; one = 1;
  char x = (char)20;
  { unsigned char r = (unsigned char)((x)++); P(1130, 0, r) }
  P(1130, 0, x)
  P(1130, 0, (x) + 1)
  P(1130, 0, sizeof(x))
}
static void c1131(void) {
  unsigned short s = (unsigned short)123456789; one = 1;
  struct { char c; signed char f; char e; } x = {1, (signed char)100, 2};
  { float r = (float)(x.f |= s * 1); P(1131, 0, r) }
  P(1131, 0, x.f)
  P(1131, 0, x.c + x.e)
}
static void c1132(void) {
  unsigned long long s = (unsigned long long)3; one = 1;
  unsigned long long x = (unsigned long long)3;
  { unsigned r = (unsigned)(x >>= s); P(1132, 0, r) }
  P(1132, 0, x)
}
static void c1133(void) {
  char s = (char)-0x123456789ll; one = 1;
  static signed char x; x = (signed char)7;
  { long long r = (long long)(x &= s); P(1133, 0, r) }
  P(1133, 0, x)
}
static void c1134(void) {
  unsigned char s = (unsigned char)70000; one = 1;
  long long y[3] = {(long long)127, (long long)127, (long long)127}, *x = y;
  { double r = (double)(--x[idx(one)]); P(1134, 0, r) }
  P(1134, 0, x[1])
}
static void c1135(void) {
  unsigned long long s = (unsigned long long)1; one = 1;
  static unsigned x; x = (unsigned)3;
  { float r = (float)(x <<= s); P(1135, 0, r) }
  P(1135, 0, x)
}
static void c1136(void) {
  long long s = (long long)-0x123456789ll; one = 1;
  unsigned y = (unsigned)-1, *x = &y;
  { double r = (double)((*x)--); P(1136, 0, r) }
  P(1136, 0, *x)
  P(1136, 0, (*x) + 1)
  P(1136, 0, sizeof(*x))
}
static void c1137(void) {
  float s = (float)3; one = 1;
  long y = (long)5, *x = &y;
  { unsigned char r = (unsigned char)(--*x); P(1137, 0, r) }
  P(1137, 0, *x)
}
static void c1138(void) {
  char s = (char)5; one = 1;
  float y = (float)100, *z = &y, **x = &z;
  { double r = (double)(**x *= s); P(1138, 0, r) }
  P(1138, 0, **x)
}
static void c1139(void) {
  double s = (double)2; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)20, 1};
  { double r = (double)(--x.f); P(1139, 0, r) }
  P(1139, 0, x.f)
  P(1139, 0, x.p + x.q * 10)
}
static void c1140(void) {
  _Bool s = (_Bool)-129; one = 1;
  static double x; x = (double)30000;
  { double r = (double)((x)++); P(1140, 0, r) }
  P(1140, 0, x)
  P(1140, 0, (x) + 1)
  P(1140, 0, sizeof(x))
}
static void c1141(void) {
  char s = (char)-0x123456789ll; one = 1;
  struct { short p : 3; short f : 9; unsigned q : 2; } x = {1, (short)-70000, 1};
  { float r = (float)(x.f = s); P(1141, 0, r) }
  P(1141, 0, x.f)
  P(1141, 0, x.p + x.q * 10)
}
static void c1142(void) {
  double s = (double)1; one = 1;
  long long x[3] = {(long long)1, (long long)1, (long long)1};
  { float r = (float)(++x[idx(1)]); P(1142, 0, r) }
  P(1142, 0, x[1])
  P(1142, 0, (x[1]) + 1)
  P(1142, 0, sizeof(x[1]))
}
static void c1143(void) {
  int s = (int)127; one = 1;
  struct { short c; struct { char h; short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (short)1;
  { double r = (double)(x->n[idx(1)].f[one] += s * 1); P(1143, 0, r) }
  P(1143, 0, y.n[1].f[1])
  P(1143, 0, (y.n[1].f[1]) + 1)
  P(1143, 0, sizeof(y.n[1].f[1]))
}
static void c1144(void) {
  unsigned short s = (unsigned short)123456789; one = 1;
  struct { unsigned p : 3; unsigned f : 7; unsigned q : 2; } x = {1, (unsigned)7, 1};
  { double r = (double)(x.f ^= s); P(1144, 0, r) }
  P(1144, 0, x.f)
  P(1144, 0, x.p + x.q * 10)
}
static void c1145(void) {
  unsigned long long s = (unsigned long long)30000; one = 1;
  struct { char c; double f; char e; } x = {1, (double)3, 2};
  { double r = (double)(x.f += s * 1); P(1145, 0, r) }
  P(1145, 0, x.f)
  P(1145, 0, x.c + x.e)
}
static void c1146(void) {
  unsigned short s = (unsigned short)-100; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)0x123456789ll, 1};
  { double r = (double)(x.f ^= s * 1); P(1146, 0, r) }
  P(1146, 0, x.f)
  P(1146, 0, x.p + x.q * 10)
}
static void c1147(void) {
  unsigned short s = (unsigned short)-0x123456789ll; one = 1;
  long long y = (long long)100, *x = &y;
  { int r = (int)((*x)++); P(1147, 0, r) }
  P(1147, 0, *x)
}
static void c1148(void) {
  unsigned char s = (unsigned char)7; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)2147483647, 1};
  { long long r = (long long)((x.f)--); P(1148, 0, r) }
  P(1148, 0, x.f)
  P(1148, 0, x.p + x.q * 10)
}
static void c1149(void) {
  char s = (char)0; one = 1;
  unsigned long long y[4] = {(unsigned long long)100, (unsigned long long)100, (unsigned long long)100, 1}, *x = y;
  { double r = (double)(*x++ <<= s); P(1149, 0, r) }
  P(1149, 0, y[0])
  P(1149, 0, x - y)
  P(1149, 0, y[1])
}
static void c1150(void) {
  char s = (char)-0x123456789ll; one = 1;
  unsigned x = (unsigned)-70000;
  { long long r = (long long)(++x); P(1150, 0, r) }
  P(1150, 0, x)
}
static void c1151(void) {
  unsigned char s = (unsigned char)-70000; one = 1;
  double y[4] = {(double)0, (double)0, (double)0, 1}, *x = y;
  { double r = (double)(*x++ += s * 1); P(1151, 0, r) }
  P(1151, 0, y[0])
  P(1151, 0, x - y)
  P(1151, 0, y[1])
}
static void c1152(void) {
  float s = (float)2; one = 1;
  unsigned long long x[3] = {(unsigned long long)90, (unsigned long long)90, (unsigned long long)90};
  { int r = (int)(x[idx(1)] -= s + one); P(1152, 0, r) }
  P(1152, 0, x[1])
}
static void c1153(void) {
  unsigned long long s = (unsigned long long)0; one = 1;
  short y[3] = {(short)127, (short)127, (short)127}, *x = y;
  { float r = (float)(++x[idx(one)]); P(1153, 0, r) }
  P(1153, 0, x[1])
  P(1153, 0, (x[1]) + 1)
  P(1153, 0, sizeof(x[1]))
}
static void c1154(void) {
  unsigned s = (unsigned)7; one = 1;
  unsigned short y = (unsigned short)70000, *z = &y, **x = &z;
  { long long r = (long long)(**x &= s); P(1154, 0, r) }
  P(1154, 0, **x)
  P(1154, 0, (**x) + 1)
  P(1154, 0, sizeof(**x))
}
static void c1155(void) {
  unsigned short s = (unsigned short)-129; one = 1;
  struct { char c; double f; char e; } x = {1, (double)2147483647, 2};
  { double r = (double)((x.f)++); P(1155, 0, r) }
  P(1155, 0, x.f)
  P(1155, 0, x.c + x.e)
}
static void c1156(void) {
  signed char s = (signed char)7; one = 1;
  struct { unsigned p : 3; unsigned f : 31; unsigned q : 2; } x = {1, (unsigned)200, 1};
  { long long r = (long long)(x.f %= s); P(1156, 0, r) }
  P(1156, 0, x.f)
  P(1156, 0, x.p + x.q * 10)
  P(1156, 0, ((int)x.f) + 1)
  P(1156, 0, sizeof(x))
}
static void c1157(void) {
  unsigned char s = (unsigned char)3; one = 1;
  struct { char c; double f; char e; } x = {1, (double)-129, 2};
  { double r = (double)((x.f)++); P(1157, 0, r) }
  P(1157, 0, x.f)
  P(1157, 0, x.c + x.e)
}
static void c1158(void) {
  unsigned s = (unsigned)0; one = 1;
  struct { char c; _Bool f; char e; } x = {1, (_Bool)-70000, 2};
  { unsigned r = (unsigned)(++x.f); P(1158, 0, r) }
  P(1158, 0, x.f)
  P(1158, 0, x.c + x.e)
}
static void c1159(void) {
  int s = (int)1; one = 1;
  struct { int p : 3; int f : 5; unsigned q : 2; } x = {1, (int)1, 1};
  { int r = (int)(x.f *= s + one); P(1159, 0, r) }
  P(1159, 0, x.f)
  P(1159, 0, x.p + x.q * 10)
}
static void c1160(void) {
  float s = (float)-70000; one = 1;
  float y = (float)-70000, *z = &y, **x = &z;
  { double r = (double)(--**x); P(1160, 0, r) }
  P(1160, 0, **x)
}
static void c1161(void) {
  float s = (float)127; one = 1;
  double y[3] = {(double)3, (double)3, (double)3}, *x = y;
  { double r = (double)(--x[idx(one)]); P(1161, 0, r) }
  P(1161, 0, x[1])
}
static void c1162(void) {
  _Bool s = (_Bool)7; one = 1;
  struct { char c; unsigned f; char e; } x = {1, (unsigned)-0x123456789ll, 2};
  { long long r = (long long)(--x.f); P(1162, 0, r) }
  P(1162, 0, x.f)
  P(1162, 0, x.c + x.e)
  P(1162, 0, (x.f) + 1)
  P(1162, 0, sizeof(x.f))
}
static void c1163(void) {
  float s = (float)2; one = 1;
  _Bool y[3] = {(_Bool)20, (_Bool)20, (_Bool)20}, *x = y;
  { int r = (int)(x[idx(one)] += s); P(1163, 0, r) }
  P(1163, 0, x[1])
  P(1163, 0, (x[1]) + 1)
  P(1163, 0, sizeof(x[1]))
}
static void c1164(void) {
  unsigned short s = (unsigned short)5; one = 1;
  int x[3] = {(int)7, (int)7, (int)7};
  { int r = (int)(x[idx(1)] *= s * 1); P(1164, 0, r) }
  P(1164, 0, x[1])
}
static void c1165(void) {
  signed char s = (signed char)1; one = 1;
  unsigned x = (unsigned)-129;
  { long long r = (long long)(x ^= s); P(1165, 0, r) }
  P(1165, 0, x)
}
static void c1166(void) {
  char s = (char)0x123456789ll; one = 1;
  struct { unsigned p : 3; unsigned f : 7; unsigned q : 2; } x = {1, (unsigned)3, 1};
  { unsigned char r = (unsigned char)(x.f = s); P(1166, 0, r) }
  P(1166, 0, x.f)
  P(1166, 0, x.p + x.q * 10)
}
static void c1167(void) {
  unsigned long long s = (unsigned long long)200; one = 1;
  char y = (char)0, *x = &y;
  { int r = (int)(++*x); P(1167, 0, r) }
  P(1167, 0, *x)
}
static void c1168(void) {
  int s = (int)-5; one = 1;
  struct { short c; struct { char h; unsigned long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned long)123456789;
  { unsigned r = (unsigned)(x->n[idx(1)].f[one] %= s); P(1168, 0, r) }
  P(1168, 0, y.n[1].f[1])
}
static void c1169(void) {
  float s = (float)1; one = 1;
  unsigned short x[3] = {(unsigned short)20, (unsigned short)20, (unsigned short)20};
  { unsigned r = (unsigned)((x[idx(1)])--); P(1169, 0, r) }
  P(1169, 0, x[1])
}
static void c1170(void) {
  short s = (short)123456789; one = 1;
  unsigned short y = (unsigned short)2147483647, *z = &y, **x = &z;
  { float r = (float)(**x |= s + one); P(1170, 0, r) }
  P(1170, 0, **x)
}
static void c1171(void) {
  float s = (float)3; one = 1;
  int y = (int)1, *z = &y, **x = &z;
  { int r = (int)(--**x); P(1171, 0, r) }
  P(1171, 0, **x)
}
static void c1172(void) {
  unsigned short s = (unsigned short)127; one = 1;
  struct { int p : 3; int f : 17; unsigned q : 2; } x = {1, (int)0, 1};
  { long long r = (long long)(x.f += s * 1); P(1172, 0, r) }
  P(1172, 0, x.f)
  P(1172, 0, x.p + x.q * 10)
}
static void c1173(void) {
  unsigned long s = (unsigned long)11; one = 1;
  struct { char c; short f; char e; } x = {1, (short)3, 2};
  { unsigned r = (unsigned)(x.f *= s * 1); P(1173, 0, r) }
  P(1173, 0, x.f)
  P(1173, 0, x.c + x.e)
}
static void c1174(void) {
  int s = (int)2; one = 1;
  struct { unsigned p : 3; unsigned f : 7; unsigned q : 2; } x = {1, (unsigned)5, 1};
  { int r = (int)(x.f = s); P(1174, 0, r) }
  P(1174, 0, x.f)
  P(1174, 0, x.p + x.q * 10)
}
static void c1175(void) {
  unsigned char s = (unsigned char)7; one = 1;
  static unsigned x; x = (unsigned)70000;
  { float r = (float)(x = s * 1); P(1175, 0, r) }
  P(1175, 0, x)
}
static void c1176(void) {
  unsigned s = (unsigned)-1; one = 1;
  long long y = (long long)7, *z = &y, **x = &z;
  { int r = (int)((**x)++); P(1176, 0, r) }
  P(1176, 0, **x)
}
static void c1177(void) {
  signed char s = (signed char)-70000; one = 1;
  char y[4] = {(char)1, (char)1, (char)1, 1}, *x = y;
  { int r = (int)(--(*x++)); P(1177, 0, r) }
  P(1177, 0, y[0])
  P(1177, 0, x - y)
  P(1177, 0, y[1])
}
static void c1178(void) {
  int s = (int)1; one = 1;
  struct { unsigned p : 3; unsigned f : 7; unsigned q : 2; } x = {1, (unsigned)1, 1};
  { long long r = (long long)(x.f = s); P(1178, 0, r) }
  P(1178, 0, x.f)
  P(1178, 0, x.p + x.q * 10)
  P(1178, 0, ((int)x.f) + 1)
  P(1178, 0, sizeof(x))
}
static void c1179(void) {
  double s = (double)0x123456789ll; one = 1;
  struct { char c; float f; char e; } x = {1, (float)123456789, 2};
  { double r = (double)(x.f += s); P(1179, 0, r) }
  P(1179, 0, x.f)
  P(1179, 0, x.c + x.e)
}
static void c1180(void) {
  unsigned short s = (unsigned short)1; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)70000, 1};
  { float r = (float)(x.f ^= s * 1); P(1180, 0, r) }
  P(1180, 0, x.f)
  P(1180, 0, x.p + x.q * 10)
}
static void c1181(void) {
  double s = (double)1; one = 1;
  struct { char c; unsigned long f; char e; } x = {1, (unsigned long)1, 2};
  { unsigned char r = (unsigned char)(x.f = s + one); P(1181, 0, r) }
  P(1181, 0, x.f)
  P(1181, 0, x.c + x.e)
}
static void c1182(void) {
  long long s = (long long)-0x123456789ll; one = 1;
  int y[3] = {(int)70000, (int)70000, (int)70000}, *x = y;
  { int r = (int)(--x[idx(one)]); P(1182, 0, r) }
  P(1182, 0, x[1])
}
static void c1183(void) {
  unsigned s = (unsigned)-5; one = 1;
  static long x; x = (long)123456789;
  { unsigned r = (unsigned)(x /= s * 1); P(1183, 0, r) }
  P(1183, 0, x)
  P(1183, 0, (x) + 1)
  P(1183, 0, sizeof(x))
}
static void c1184(void) {
  float s = (float)1; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)20, 1};
  { long long r = (long long)((x.f)--); P(1184, 0, r) }
  P(1184, 0, x.f)
  P(1184, 0, x.p + x.q * 10)
}
static void c1185(void) {
  char s = (char)1; one = 1;
  _Bool y = (_Bool)7, *x = &y;
  { double r = (double)(++*x); P(1185, 0, r) }
  P(1185, 0, *x)
}
static void c1186(void) {
  float s = (float)3; one = 1;
  signed char y[4] = {(signed char)20, (signed char)20, (signed char)20, 1}, *x = y;
  { unsigned r = (unsigned)(*x++ *= s + one); P(1186, 0, r) }
  P(1186, 0, y[0])
  P(1186, 0, x - y)
  P(1186, 0, y[1])
  P(1186, 0, (y[0]) + 1)
  P(1186, 0, sizeof(y[0]))
}
static void c1187(void) {
  long s = (long)2; one = 1;
  unsigned y[4] = {(unsigned)123456789, (unsigned)123456789, (unsigned)123456789, 1}, *x = y;
  { long long r = (long long)(*x++ >>= s); P(1187, 0, r) }
  P(1187, 0, y[0])
  P(1187, 0, x - y)
  P(1187, 0, y[1])
  P(1187, 0, (y[0]) + 1)
  P(1187, 0, sizeof(y[0]))
}
static void c1188(void) {
  float s = (float)1; one = 1;
  unsigned long long y[4] = {(unsigned long long)5, (unsigned long long)5, (unsigned long long)5, 1}, *x = y;
  { unsigned r = (unsigned)(--(*x++)); P(1188, 0, r) }
  P(1188, 0, y[0])
  P(1188, 0, x - y)
  P(1188, 0, y[1])
  P(1188, 0, (y[0]) + 1)
  P(1188, 0, sizeof(y[0]))
}
static void c1189(void) {
  short s = (short)7; one = 1;
  unsigned char y = (unsigned char)-1, *x = &y;
  { unsigned r = (unsigned)(*x %= s); P(1189, 0, r) }
  P(1189, 0, *x)
  P(1189, 0, (*x) + 1)
  P(1189, 0, sizeof(*x))
}
static void c1190(void) {
  unsigned short s = (unsigned short)-70000; one = 1;
  _Bool y[3] = {(_Bool)-70000, (_Bool)-70000, (_Bool)-70000}, *x = y;
  { double r = (double)((x[idx(one)])++); P(1190, 0, r) }
  P(1190, 0, x[1])
}
static void c1191(void) {
  char s = (char)7; one = 1;
  float x[3] = {(float)-129, (float)-129, (float)-129};
  { double r = (double)(x[idx(1)] += s + one); P(1191, 0, r) }
  P(1191, 0, x[1])
}
static void c1192(void) {
  double s = (double)3; one = 1;
  long x = (long)5;
  { unsigned char r = (unsigned char)((x)++); P(1192, 0, r) }
  P(1192, 0, x)
  P(1192, 0, (x) + 1)
  P(1192, 0, sizeof(x))
}
static void c1193(void) {
  char s = (char)-70000; one = 1;
  int x = (int)30000;
  { unsigned r = (unsigned)(x -= s); P(1193, 0, r) }
  P(1193, 0, x)
}
static void c1194(void) {
  short s = (short)-5; one = 1;
  unsigned short x = (unsigned short)100;
  { int r = (int)(x %= s); P(1194, 0, r) }
  P(1194, 0, x)
}
static void c1195(void) {
  signed char s = (signed char)3; one = 1;
  _Bool y[4] = {(_Bool)-70000, (_Bool)-70000, (_Bool)-70000, 1}, *x = y;
  { unsigned char r = (unsigned char)(*x++ /= s); P(1195, 0, r) }
  P(1195, 0, y[0])
  P(1195, 0, x - y)
  P(1195, 0, y[1])
  P(1195, 0, (y[0]) + 1)
  P(1195, 0, sizeof(y[0]))
}
static void c1196(void) {
  _Bool s = (_Bool)7; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)70000, 1};
  { unsigned char r = (unsigned char)(x.f /= s + one); P(1196, 0, r) }
  P(1196, 0, x.f)
  P(1196, 0, x.p + x.q * 10)
}
static void c1197(void) {
  unsigned long s = (unsigned long)7; one = 1;
  struct { short c; struct { char h; int f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (int)-100;
  { int r = (int)(x->n[idx(1)].f[one] %= s); P(1197, 0, r) }
  P(1197, 0, y.n[1].f[1])
}
static void c1198(void) {
  double s = (double)11; one = 1;
  double y = (double)100, *x = &y;
  { double r = (double)(*x *= s * 1); P(1198, 0, r) }
  P(1198, 0, *x)
}
static void c1199(void) {
  unsigned char s = (unsigned char)100; one = 1;
  struct { short c; struct { char h; unsigned short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned short)-100;
  { long long r = (long long)(x->n[idx(1)].f[one] |= s); P(1199, 0, r) }
  P(1199, 0, y.n[1].f[1])
}
static void c1200(void) {
  unsigned long long s = (unsigned long long)-0x123456789ll; one = 1;
  unsigned long x = (unsigned long)-129;
  { double r = (double)(++x); P(1200, 0, r) }
  P(1200, 0, x)
  P(1200, 0, (x) + 1)
  P(1200, 0, sizeof(x))
}
static void c1201(void) {
  float s = (float)1; one = 1;
  struct { short p : 3; short f : 9; unsigned q : 2; } x = {1, (short)5, 1};
  { double r = (double)(x.f += s * 1); P(1201, 0, r) }
  P(1201, 0, x.f)
  P(1201, 0, x.p + x.q * 10)
}
static void c1202(void) {
  float s = (float)1; one = 1;
  unsigned long long y[4] = {(unsigned long long)1, (unsigned long long)1, (unsigned long long)1, 1}, *x = y;
  { unsigned r = (unsigned)(*x++ *= s); P(1202, 0, r) }
  P(1202, 0, y[0])
  P(1202, 0, x - y)
  P(1202, 0, y[1])
}
static void c1203(void) {
  float s = (float)3; one = 1;
  long y = (long)20, *x = &y;
  { long long r = (long long)(--*x); P(1203, 0, r) }
  P(1203, 0, *x)
}
static void c1204(void) {
  long long s = (long long)-129; one = 1;
  struct { char c; signed char f; char e; } x = {1, (signed char)200, 2};
  { unsigned r = (unsigned)((x.f)++); P(1204, 0, r) }
  P(1204, 0, x.f)
  P(1204, 0, x.c + x.e)
}
static void c1205(void) {
  double s = (double)11; one = 1;
  struct { char c; float f; char e; } x = {1, (float)100, 2};
  { double r = (double)(x.f *= s); P(1205, 0, r) }
  P(1205, 0, x.f)
  P(1205, 0, x.c + x.e)
  P(1205, 0, (x.f) + 1)
  P(1205, 0, sizeof(x.f))
}
static void c1206(void) {
  float s = (float)-0x123456789ll; one = 1;
  float x[3] = {(float)7, (float)7, (float)7};
  { double r = (double)(x[idx(1)] += s); P(1206, 0, r) }
  P(1206, 0, x[1])
}
static void c1207(void) {
  char s = (char)0; one = 1;
  unsigned x = (unsigned)-0x123456789ll;
  { unsigned char r = (unsigned char)(x &= s); P(1207, 0, r) }
  P(1207, 0, x)
}
static void c1208(void) {
  unsigned char s = (unsigned char)30000; one = 1;
  float y = (float)100, *x = &y;
  { double r = (double)(--*x); P(1208, 0, r) }
  P(1208, 0, *x)
}
static void c1209(void) {
  int s = (int)200; one = 1;
  double x = (double)3;
  { double r = (double)(--x); P(1209, 0, r) }
  P(1209, 0, x)
}
static void c1210(void) {
  float s = (float)2; one = 1;
  int y = (int)20, *x = &y;
  { unsigned r = (unsigned)(*x = s); P(1210, 0, r) }
  P(1210, 0, *x)
}
static void c1211(void) {
  int s = (int)7; one = 1;
  signed char x[3] = {(signed char)-70000, (signed char)-70000, (signed char)-70000};
  { unsigned char r = (unsigned char)(x[idx(1)] /= s); P(1211, 0, r) }
  P(1211, 0, x[1])
}
static void c1212(void) {
  int s = (int)1; one = 1;
  struct { short c; struct { char h; unsigned long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned long)200;
  { unsigned char r = (unsigned char)(x->n[idx(1)].f[one] -= s + one); P(1212, 0, r) }
  P(1212, 0, y.n[1].f[1])
  P(1212, 0, (y.n[1].f[1]) + 1)
  P(1212, 0, sizeof(y.n[1].f[1]))
}
static void c1213(void) {
  unsigned s = (unsigned)-0x123456789ll; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)-129, 1};
  { int r = (int)(x.f += s + one); P(1213, 0, r) }
  P(1213, 0, x.f)
  P(1213, 0, x.p + x.q * 10)
  P(1213, 0, ((int)x.f) + 1)
  P(1213, 0, sizeof(x))
}
static void c1214(void) {
  unsigned long long s = (unsigned long long)-129; one = 1;
  float y[4] = {(float)3, (float)3, (float)3, 1}, *x = y;
  { double r = (double)(++(*x++)); P(1214, 0, r) }
  P(1214, 0, y[0])
  P(1214, 0, x - y)
  P(1214, 0, y[1])
}
static void c1215(void) {
  unsigned char s = (unsigned char)-1; one = 1;
  unsigned char y[3] = {(unsigned char)70000, (unsigned char)70000, (unsigned char)70000}, *x = y;
  { float r = (float)(x[idx(one)] = s + one); P(1215, 0, r) }
  P(1215, 0, x[1])
}
static void c1216(void) {
  unsigned long long s = (unsigned long long)-100; one = 1;
  char y[4] = {(char)1, (char)1, (char)1, 1}, *x = y;
  { int r = (int)((*x++)--); P(1216, 0, r) }
  P(1216, 0, y[0])
  P(1216, 0, x - y)
  P(1216, 0, y[1])
}
static void c1217(void) {
  unsigned short s = (unsigned short)100; one = 1;
  short y[3] = {(short)-100, (short)-100, (short)-100}, *x = y;
  { unsigned r = (unsigned)(x[idx(one)] /= s * 1); P(1217, 0, r) }
  P(1217, 0, x[1])
}
static void c1218(void) {
  float s = (float)11; one = 1;
  struct { char c; float f; char e; } x = {1, (float)3, 2};
  { double r = (double)(x.f *= s); P(1218, 0, r) }
  P(1218, 0, x.f)
  P(1218, 0, x.c + x.e)
  P(1218, 0, (x.f) + 1)
  P(1218, 0, sizeof(x.f))
}
static void c1219(void) {
  int s = (int)3; one = 1;
  double y = (double)1, *x = &y;
  { double r = (double)(*x = s * 1); P(1219, 0, r) }
  P(1219, 0, *x)
}
static void c1220(void) {
  float s = (float)2; one = 1;
  struct { int p : 3; int f : 17; unsigned q : 2; } x = {1, (int)5, 1};
  { double r = (double)(x.f *= s * 1); P(1220, 0, r) }
  P(1220, 0, x.f)
  P(1220, 0, x.p + x.q * 10)
}
static void c1221(void) {
  double s = (double)2; one = 1;
  signed char y[3] = {(signed char)90, (signed char)90, (signed char)90}, *x = y;
  { double r = (double)(x[idx(one)] -= s * 1); P(1221, 0, r) }
  P(1221, 0, x[1])
  P(1221, 0, (x[1]) + 1)
  P(1221, 0, sizeof(x[1]))
}
static void c1222(void) {
  int s = (int)7; one = 1;
  long long y = (long long)-1, *z = &y, **x = &z;
  { long long r = (long long)(**x &= s); P(1222, 0, r) }
  P(1222, 0, **x)
  P(1222, 0, (**x) + 1)
  P(1222, 0, sizeof(**x))
}
static void c1223(void) {
  float s = (float)3; one = 1;
  _Bool y = (_Bool)5, *z = &y, **x = &z;
  { unsigned char r = (unsigned char)(++**x); P(1223, 0, r) }
  P(1223, 0, **x)
}
static void c1224(void) {
  unsigned long long s = (unsigned long long)30000; one = 1;
  struct { unsigned p : 3; unsigned f : 7; unsigned q : 2; } x = {1, (unsigned)2147483647, 1};
  { double r = (double)(x.f -= s); P(1224, 0, r) }
  P(1224, 0, x.f)
  P(1224, 0, x.p + x.q * 10)
  P(1224, 0, ((int)x.f) + 1)
  P(1224, 0, sizeof(x))
}
static void c1225(void) {
  double s = (double)1; one = 1;
  unsigned x[3] = {(unsigned)20, (unsigned)20, (unsigned)20};
  { unsigned r = (unsigned)(x[idx(1)] += s + one); P(1225, 0, r) }
  P(1225, 0, x[1])
}
static void c1226(void) {
  unsigned long s = (unsigned long)0; one = 1;
  double y = (double)30000, *x = &y;
  { double r = (double)((*x)--); P(1226, 0, r) }
  P(1226, 0, *x)
  P(1226, 0, (*x) + 1)
  P(1226, 0, sizeof(*x))
}
static void c1227(void) {
  double s = (double)1; one = 1;
  struct { char c; float f; char e; } x = {1, (float)100, 2};
  { double r = (double)((x.f)++); P(1227, 0, r) }
  P(1227, 0, x.f)
  P(1227, 0, x.c + x.e)
  P(1227, 0, (x.f) + 1)
  P(1227, 0, sizeof(x.f))
}
static void c1228(void) {
  _Bool s = (_Bool)-70000; one = 1;
  struct { char c; unsigned f; char e; } x = {1, (unsigned)0, 2};
  { unsigned r = (unsigned)(x.f ^= s); P(1228, 0, r) }
  P(1228, 0, x.f)
  P(1228, 0, x.c + x.e)
}
static void c1229(void) {
  double s = (double)1; one = 1;
  static char x; x = (char)5;
  { long long r = (long long)(--x); P(1229, 0, r) }
  P(1229, 0, x)
}
static void c1230(void) {
  unsigned s = (unsigned)3; one = 1;
  unsigned long x = (unsigned long)-100;
  { unsigned char r = (unsigned char)(x += s); P(1230, 0, r) }
  P(1230, 0, x)
  P(1230, 0, (x) + 1)
  P(1230, 0, sizeof(x))
}
static void c1231(void) {
  unsigned long s = (unsigned long)100; one = 1;
  struct { short c; struct { char h; long long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (long long)-1;
  { unsigned r = (unsigned)(x->n[idx(1)].f[one] ^= s); P(1231, 0, r) }
  P(1231, 0, y.n[1].f[1])
}
static void c1232(void) {
  _Bool s = (_Bool)127; one = 1;
  struct { short c; struct { char h; short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (short)7;
  { double r = (double)(x->n[idx(1)].f[one] &= s); P(1232, 0, r) }
  P(1232, 0, y.n[1].f[1])
}
static void c1233(void) {
  unsigned short s = (unsigned short)123456789; one = 1;
  struct { char c; unsigned char f; char e; } x = {1, (unsigned char)127, 2};
  { int r = (int)((x.f)--); P(1233, 0, r) }
  P(1233, 0, x.f)
  P(1233, 0, x.c + x.e)
}
static void c1234(void) {
  unsigned short s = (unsigned short)70000; one = 1;
  unsigned long x[3] = {(unsigned long)7, (unsigned long)7, (unsigned long)7};
  { long long r = (long long)(x[idx(1)] += s + one); P(1234, 0, r) }
  P(1234, 0, x[1])
}
static void c1235(void) {
  unsigned long s = (unsigned long)-129; one = 1;
  static float x; x = (float)-0x123456789ll;
  { double r = (double)(x = s); P(1235, 0, r) }
  P(1235, 0, x)
}
static void c1236(void) {
  unsigned long long s = (unsigned long long)-0x123456789ll; one = 1;
  static unsigned x; x = (unsigned)3;
  { unsigned char r = (unsigned char)(x -= s); P(1236, 0, r) }
  P(1236, 0, x)
}
static void c1237(void) {
  long long s = (long long)3; one = 1;
  struct { char c; double f; char e; } x = {1, (double)2147483647, 2};
  { double r = (double)(x.f = s); P(1237, 0, r) }
  P(1237, 0, x.f)
  P(1237, 0, x.c + x.e)
  P(1237, 0, (x.f) + 1)
  P(1237, 0, sizeof(x.f))
}
static void c1238(void) {
  _Bool s = (_Bool)-100; one = 1;
  struct { char c; short f; char e; } x = {1, (short)3, 2};
  { int r = (int)(x.f += s + one); P(1238, 0, r) }
  P(1238, 0, x.f)
  P(1238, 0, x.c + x.e)
}
static void c1239(void) {
  int s = (int)30000; one = 1;
  char y[3] = {(char)-70000, (char)-70000, (char)-70000}, *x = y;
  { unsigned char r = (unsigned char)(x[idx(one)] += s * 1); P(1239, 0, r) }
  P(1239, 0, x[1])
  P(1239, 0, (x[1]) + 1)
  P(1239, 0, sizeof(x[1]))
}
static void c1240(void) {
  float s = (float)3; one = 1;
  _Bool y[3] = {(_Bool)20, (_Bool)20, (_Bool)20}, *x = y;
  { long long r = (long long)(x[idx(one)] /= s * 1); P(1240, 0, r) }
  P(1240, 0, x[1])
}
static void c1241(void) {
  float s = (float)1; one = 1;
  struct { short c; struct { char h; unsigned f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned)5;
  { unsigned r = (unsigned)(--x->n[idx(1)].f[one]); P(1241, 0, r) }
  P(1241, 0, y.n[1].f[1])
}
static void c1242(void) {
  char s = (char)3; one = 1;
  static short x; x = (short)100;
  { unsigned r = (unsigned)(x %= s); P(1242, 0, r) }
  P(1242, 0, x)
}
static void c1243(void) {
  float s = (float)2; one = 1;
  signed char y[3] = {(signed char)20, (signed char)20, (signed char)20}, *x = y;
  { unsigned r = (unsigned)(x[idx(one)] *= s); P(1243, 0, r) }
  P(1243, 0, x[1])
}
static void c1244(void) {
  float s = (float)11; one = 1;
  double y[4] = {(double)7, (double)7, (double)7, 1}, *x = y;
  { double r = (double)(*x++ *= s); P(1244, 0, r) }
  P(1244, 0, y[0])
  P(1244, 0, x - y)
  P(1244, 0, y[1])
  P(1244, 0, (y[0]) + 1)
  P(1244, 0, sizeof(y[0]))
}
static void c1245(void) {
  unsigned long s = (unsigned long)11; one = 1;
  unsigned y = (unsigned)7, *x = &y;
  { long long r = (long long)(*x *= s + one); P(1245, 0, r) }
  P(1245, 0, *x)
}
static void c1246(void) {
  float s = (float)1; one = 1;
  int y = (int)5, *z = &y, **x = &z;
  { unsigned r = (unsigned)(--**x); P(1246, 0, r) }
  P(1246, 0, **x)
  P(1246, 0, (**x) + 1)
  P(1246, 0, sizeof(**x))
}
static void c1247(void) {
  unsigned s = (unsigned)7; one = 1;
  struct { unsigned p : 3; unsigned f : 31; unsigned q : 2; } x = {1, (unsigned)-70000, 1};
  { double r = (double)(x.f ^= s); P(1247, 0, r) }
  P(1247, 0, x.f)
  P(1247, 0, x.p + x.q * 10)
}
static void c1248(void) {
  float s = (float)3; one = 1;
  struct { char c; signed char f; char e; } x = {1, (signed char)20, 2};
  { int r = (int)(x.f = s + one); P(1248, 0, r) }
  P(1248, 0, x.f)
  P(1248, 0, x.c + x.e)
}
static void c1249(void) {
  float s = (float)2; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)20, 1};
  { float r = (float)(x.f *= s); P(1249, 0, r) }
  P(1249, 0, x.f)
  P(1249, 0, x.p + x.q * 10)
  P(1249, 0, ((int)x.f) + 1)
  P(1249, 0, sizeof(x))
}
static void c1250(void) {
  long s = (long)7; one = 1;
  unsigned short y[4] = {(unsigned short)3, (unsigned short)3, (unsigned short)3, 1}, *x = y;
  { long long r = (long long)(*x++ %= s); P(1250, 0, r) }
  P(1250, 0, y[0])
  P(1250, 0, x - y)
  P(1250, 0, y[1])
  P(1250, 0, (y[0]) + 1)
  P(1250, 0, sizeof(y[0]))
}
static void c1251(void) {
  unsigned long s = (unsigned long)7; one = 1;
  double x[3] = {(double)-0x123456789ll, (double)-0x123456789ll, (double)-0x123456789ll};
  { double r = (double)(x[idx(1)] /= s); P(1251, 0, r) }
  P(1251, 0, x[1])
}
static void c1252(void) {
  unsigned long long s = (unsigned long long)2147483647; one = 1;
  struct { char c; double f; char e; } x = {1, (double)-129, 2};
  { double r = (double)(x.f += s * 1); P(1252, 0, r) }
  P(1252, 0, x.f)
  P(1252, 0, x.c + x.e)
}
static void c1253(void) {
  unsigned long s = (unsigned long)-0x123456789ll; one = 1;
  unsigned long long y = (unsigned long long)127, *x = &y;
  { int r = (int)(*x &= s); P(1253, 0, r) }
  P(1253, 0, *x)
  P(1253, 0, (*x) + 1)
  P(1253, 0, sizeof(*x))
}
static void c1254(void) {
  double s = (double)1; one = 1;
  unsigned char y = (unsigned char)5, *x = &y;
  { long long r = (long long)(*x = s); P(1254, 0, r) }
  P(1254, 0, *x)
  P(1254, 0, (*x) + 1)
  P(1254, 0, sizeof(*x))
}
static void c1255(void) {
  short s = (short)-100; one = 1;
  _Bool x = (_Bool)30000;
  { double r = (double)(x += s * 1); P(1255, 0, r) }
  P(1255, 0, x)
  P(1255, 0, (x) + 1)
  P(1255, 0, sizeof(x))
}
static void c1256(void) {
  int s = (int)2; one = 1;
  short y[4] = {(short)0, (short)0, (short)0, 1}, *x = y;
  { int r = (int)(*x++ >>= s); P(1256, 0, r) }
  P(1256, 0, y[0])
  P(1256, 0, x - y)
  P(1256, 0, y[1])
  P(1256, 0, (y[0]) + 1)
  P(1256, 0, sizeof(y[0]))
}
static void c1257(void) {
  unsigned long long s = (unsigned long long)1; one = 1;
  unsigned y[3] = {(unsigned)30000, (unsigned)30000, (unsigned)30000}, *x = y;
  { double r = (double)((x[idx(one)])--); P(1257, 0, r) }
  P(1257, 0, x[1])
  P(1257, 0, (x[1]) + 1)
  P(1257, 0, sizeof(x[1]))
}
static void c1258(void) {
  double s = (double)-100; one = 1;
  struct { char c; double f; char e; } x = {1, (double)2147483647, 2};
  { double r = (double)(x.f = s + one); P(1258, 0, r) }
  P(1258, 0, x.f)
  P(1258, 0, x.c + x.e)
}
static void c1259(void) {
  char s = (char)127; one = 1;
  struct { char c; unsigned long long f; char e; } x = {1, (unsigned long long)70000, 2};
  { unsigned r = (unsigned)((x.f)++); P(1259, 0, r) }
  P(1259, 0, x.f)
  P(1259, 0, x.c + x.e)
}
static void c1260(void) {
  _Bool s = (_Bool)-1; one = 1;
  unsigned short x = (unsigned short)200;
  { float r = (float)(x += s * 1); P(1260, 0, r) }
  P(1260, 0, x)
}
static void c1261(void) {
  int s = (int)2147483647; one = 1;
  signed char y[3] = {(signed char)3, (signed char)3, (signed char)3}, *x = y;
  { int r = (int)((x[idx(one)])++); P(1261, 0, r) }
  P(1261, 0, x[1])
}
static void c1262(void) {
  float s = (float)3; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)20, 1};
  { double r = (double)(x.f = s + one); P(1262, 0, r) }
  P(1262, 0, x.f)
  P(1262, 0, x.p + x.q * 10)
  P(1262, 0, ((int)x.f) + 1)
  P(1262, 0, sizeof(x))
}
static void c1263(void) {
  long s = (long)-3; one = 1;
  double y = (double)100, *x = &y;
  { double r = (double)(*x *= s); P(1263, 0, r) }
  P(1263, 0, *x)
}
static void c1264(void) {
  unsigned char s = (unsigned char)0; one = 1;
  _Bool x[3] = {(_Bool)30000, (_Bool)30000, (_Bool)30000};
  { long long r = (long long)((x[idx(1)])++); P(1264, 0, r) }
  P(1264, 0, x[1])
}
static void c1265(void) {
  int s = (int)2; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)5, 1};
  { float r = (float)(x.f += s); P(1265, 0, r) }
  P(1265, 0, x.f)
  P(1265, 0, x.p + x.q * 10)
  P(1265, 0, ((int)x.f) + 1)
  P(1265, 0, sizeof(x))
}
static void c1266(void) {
  short s = (short)3; one = 1;
  struct { short p : 3; short f : 9; unsigned q : 2; } x = {1, (short)127, 1};
  { int r = (int)(++x.f); P(1266, 0, r) }
  P(1266, 0, x.f)
  P(1266, 0, x.p + x.q * 10)
  P(1266, 0, ((int)x.f) + 1)
  P(1266, 0, sizeof(x))
}
static void c1267(void) {
  short s = (short)127; one = 1;
  long y = (long)123456789, *z = &y, **x = &z;
  { double r = (double)(**x += s); P(1267, 0, r) }
  P(1267, 0, **x)
}
static void c1268(void) {
  float s = (float)7; one = 1;
  float y = (float)123456789, *x = &y;
  { double r = (double)(*x /= s * 1); P(1268, 0, r) }
  P(1268, 0, *x)
}
static void c1269(void) {
  long long s = (long long)0; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)200, 1};
  { float r = (float)(--x.f); P(1269, 0, r) }
  P(1269, 0, x.f)
  P(1269, 0, x.p + x.q * 10)
}
static void c1270(void) {
  double s = (double)2; one = 1;
  unsigned long long x = (unsigned long long)1;
  { unsigned r = (unsigned)((x)++); P(1270, 0, r) }
  P(1270, 0, x)
}
static void c1271(void) {
  unsigned char s = (unsigned char)30000; one = 1;
  struct { short c; struct { char h; char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (char)1;
  { int r = (int)(--x->n[idx(1)].f[one]); P(1271, 0, r) }
  P(1271, 0, y.n[1].f[1])
  P(1271, 0, (y.n[1].f[1]) + 1)
  P(1271, 0, sizeof(y.n[1].f[1]))
}
static void c1272(void) {
  unsigned long s = (unsigned long)-100; one = 1;
  float y[4] = {(float)0, (float)0, (float)0, 1}, *x = y;
  { double r = (double)((*x++)++); P(1272, 0, r) }
  P(1272, 0, y[0])
  P(1272, 0, x - y)
  P(1272, 0, y[1])
}
static void c1273(void) {
  double s = (double)2; one = 1;
  struct { char c; int f; char e; } x = {1, (int)5, 2};
  { int r = (int)((x.f)++); P(1273, 0, r) }
  P(1273, 0, x.f)
  P(1273, 0, x.c + x.e)
}
static void c1274(void) {
  float s = (float)1; one = 1;
  char y = (char)5, *z = &y, **x = &z;
  { long long r = (long long)(**x += s * 1); P(1274, 0, r) }
  P(1274, 0, **x)
  P(1274, 0, (**x) + 1)
  P(1274, 0, sizeof(**x))
}
static void c1275(void) {
  int s = (int)3; one = 1;
  struct { unsigned p : 3; _Bool f : 1; unsigned q : 2; } x = {1, (_Bool)1, 1};
  { int r = (int)(x.f += s); P(1275, 0, r) }
  P(1275, 0, x.f)
  P(1275, 0, x.p + x.q * 10)
}
static void c1276(void) {
  char s = (char)7; one = 1;
  char y = (char)7, *z = &y, **x = &z;
  { unsigned char r = (unsigned char)(++**x); P(1276, 0, r) }
  P(1276, 0, **x)
}
static void c1277(void) {
  double s = (double)3; one = 1;
  unsigned long y = (unsigned long)5, *x = &y;
  { unsigned char r = (unsigned char)((*x)++); P(1277, 0, r) }
  P(1277, 0, *x)
}
static void c1278(void) {
  int s = (int)3; one = 1;
  float x = (float)123456789;
  { double r = (double)(++x); P(1278, 0, r) }
  P(1278, 0, x)
}
static void c1279(void) {
  char s = (char)100; one = 1;
  struct { char c; double f; char e; } x = {1, (double)0x123456789ll, 2};
  { double r = (double)(x.f /= s * 1); P(1279, 0, r) }
  P(1279, 0, x.f)
  P(1279, 0, x.c + x.e)
  P(1279, 0, (x.f) + 1)
  P(1279, 0, sizeof(x.f))
}
static void c1280(void) {
  double s = (double)1; one = 1;
  static short x; x = (short)20;
  { unsigned r = (unsigned)(x += s * 1); P(1280, 0, r) }
  P(1280, 0, x)
}
static void c1281(void) {
  double s = (double)2; one = 1;
  static unsigned short x; x = (unsigned short)1;
  { unsigned r = (unsigned)(x /= s); P(1281, 0, r) }
  P(1281, 0, x)
}
static void c1282(void) {
  unsigned long s = (unsigned long)-1; one = 1;
  long y = (long)5, *z = &y, **x = &z;
  { long long r = (long long)(**x += s); P(1282, 0, r) }
  P(1282, 0, **x)
  P(1282, 0, (**x) + 1)
  P(1282, 0, sizeof(**x))
}
static void c1283(void) {
  double s = (double)70000; one = 1;
  double y[4] = {(double)-0x123456789ll, (double)-0x123456789ll, (double)-0x123456789ll, 1}, *x = y;
  { double r = (double)(++(*x++)); P(1283, 0, r) }
  P(1283, 0, y[0])
  P(1283, 0, x - y)
  P(1283, 0, y[1])
  P(1283, 0, (y[0]) + 1)
  P(1283, 0, sizeof(y[0]))
}
static void c1284(void) {
  signed char s = (signed char)-5; one = 1;
  char x[3] = {(char)123456789, (char)123456789, (char)123456789};
  { long long r = (long long)(x[idx(1)] /= s + one); P(1284, 0, r) }
  P(1284, 0, x[1])
}
static void c1285(void) {
  double s = (double)-70000; one = 1;
  double x = (double)30000;
  { double r = (double)((x)++); P(1285, 0, r) }
  P(1285, 0, x)
}
static void c1286(void) {
  float s = (float)2; one = 1;
  long y[4] = {(long)1, (long)1, (long)1, 1}, *x = y;
  { double r = (double)((*x++)++); P(1286, 0, r) }
  P(1286, 0, y[0])
  P(1286, 0, x - y)
  P(1286, 0, y[1])
}
static void c1287(void) {
  int s = (int)123456789; one = 1;
  struct { unsigned p : 3; _Bool f : 1; unsigned q : 2; } x = {1, (_Bool)1, 1};
  { float r = (float)(x.f -= s); P(1287, 0, r) }
  P(1287, 0, x.f)
  P(1287, 0, x.p + x.q * 10)
  P(1287, 0, ((int)x.f) + 1)
  P(1287, 0, sizeof(x))
}
static void c1288(void) {
  int s = (int)127; one = 1;
  unsigned y = (unsigned)200, *x = &y;
  { unsigned char r = (unsigned char)(*x += s + one); P(1288, 0, r) }
  P(1288, 0, *x)
}
static void c1289(void) {
  short s = (short)-1; one = 1;
  double x[3] = {(double)1, (double)1, (double)1};
  { double r = (double)((x[idx(1)])--); P(1289, 0, r) }
  P(1289, 0, x[1])
}
static void c1290(void) {
  double s = (double)2; one = 1;
  unsigned long long x = (unsigned long long)20;
  { int r = (int)(--x); P(1290, 0, r) }
  P(1290, 0, x)
}
static void c1291(void) {
  double s = (double)2; one = 1;
  long long y[3] = {(long long)5, (long long)5, (long long)5}, *x = y;
  { long long r = (long long)(++x[idx(one)]); P(1291, 0, r) }
  P(1291, 0, x[1])
  P(1291, 0, (x[1]) + 1)
  P(1291, 0, sizeof(x[1]))
}
static void c1292(void) {
  double s = (double)3; one = 1;
  char x[3] = {(char)5, (char)5, (char)5};
  { unsigned char r = (unsigned char)(x[idx(1)] /= s * 1); P(1292, 0, r) }
  P(1292, 0, x[1])
}
static void c1293(void) {
  _Bool s = (_Bool)70000; one = 1;
  unsigned x = (unsigned)-100;
  { unsigned r = (unsigned)(x ^= s); P(1293, 0, r) }
  P(1293, 0, x)
  P(1293, 0, (x) + 1)
  P(1293, 0, sizeof(x))
}
static void c1294(void) {
  unsigned long long s = (unsigned long long)200; one = 1;
  _Bool y[4] = {(_Bool)3, (_Bool)3, (_Bool)3, 1}, *x = y;
  { float r = (float)(*x++ ^= s * 1); P(1294, 0, r) }
  P(1294, 0, y[0])
  P(1294, 0, x - y)
  P(1294, 0, y[1])
  P(1294, 0, (y[0]) + 1)
  P(1294, 0, sizeof(y[0]))
}
static void c1295(void) {
  unsigned long s = (unsigned long)127; one = 1;
  static char x; x = (char)2147483647;
  { float r = (float)((x)++); P(1295, 0, r) }
  P(1295, 0, x)
}
static void c1296(void) {
  signed char s = (signed char)100; one = 1;
  struct { short p : 3; short f : 9; unsigned q : 2; } x = {1, (short)-1, 1};
  { double r = (double)((x.f)++); P(1296, 0, r) }
  P(1296, 0, x.f)
  P(1296, 0, x.p + x.q * 10)
}
static void c1297(void) {
  int s = (int)7; one = 1;
  short x[3] = {(short)7, (short)7, (short)7};
  { unsigned r = (unsigned)(x[idx(1)] /= s); P(1297, 0, r) }
  P(1297, 0, x[1])
}
static void c1298(void) {
  int s = (int)-1; one = 1;
  struct { char c; _Bool f; char e; } x = {1, (_Bool)-100, 2};
  { long long r = (long long)(x.f += s + one); P(1298, 0, r) }
  P(1298, 0, x.f)
  P(1298, 0, x.c + x.e)
  P(1298, 0, (x.f) + 1)
  P(1298, 0, sizeof(x.f))
}
static void c1299(void) {
  unsigned char s = (unsigned char)-1; one = 1;
  struct { char c; char f; char e; } x = {1, (char)0x123456789ll, 2};
  { float r = (float)(x.f += s); P(1299, 0, r) }
  P(1299, 0, x.f)
  P(1299, 0, x.c + x.e)
}
static void c1300(void) {
  unsigned long long s = (unsigned long long)-129; one = 1;
  _Bool y[3] = {(_Bool)30000, (_Bool)30000, (_Bool)30000}, *x = y;
  { double r = (double)(++x[idx(one)]); P(1300, 0, r) }
  P(1300, 0, x[1])
  P(1300, 0, (x[1]) + 1)
  P(1300, 0, sizeof(x[1]))
}
static void c1301(void) {
  double s = (double)3; one = 1;
  _Bool y = (_Bool)1, *z = &y, **x = &z;
  { float r = (float)((**x)++); P(1301, 0, r) }
  P(1301, 0, **x)
}
static void c1302(void) {
  float s = (float)3; one = 1;
  short x[3] = {(short)90, (short)90, (short)90};
  { double r = (double)(x[idx(1)] -= s * 1); P(1302, 0, r) }
  P(1302, 0, x[1])
}
static void c1303(void) {
  float s = (float)2; one = 1;
  signed char y[4] = {(signed char)1, (signed char)1, (signed char)1, 1}, *x = y;
  { float r = (float)(--(*x++)); P(1303, 0, r) }
  P(1303, 0, y[0])
  P(1303, 0, x - y)
  P(1303, 0, y[1])
  P(1303, 0, (y[0]) + 1)
  P(1303, 0, sizeof(y[0]))
}
static void c1304(void) {
  unsigned long long s = (unsigned long long)7; one = 1;
  struct { char c; unsigned f; char e; } x = {1, (unsigned)100, 2};
  { int r = (int)(x.f = s); P(1304, 0, r) }
  P(1304, 0, x.f)
  P(1304, 0, x.c + x.e)
  P(1304, 0, (x.f) + 1)
  P(1304, 0, sizeof(x.f))
}
static void c1305(void) {
  unsigned s = (unsigned)2147483647; one = 1;
  struct { char c; float f; char e; } x = {1, (float)0, 2};
  { double r = (double)((x.f)--); P(1305, 0, r) }
  P(1305, 0, x.f)
  P(1305, 0, x.c + x.e)
}
static void c1306(void) {
  unsigned long s = (unsigned long)3; one = 1;
  unsigned short y = (unsigned short)-129, *z = &y, **x = &z;
  { unsigned char r = (unsigned char)(--**x); P(1306, 0, r) }
  P(1306, 0, **x)
}
static void c1307(void) {
  unsigned s = (unsigned)30000; one = 1;
  unsigned char x = (unsigned char)-1;
  { float r = (float)(x -= s + one); P(1307, 0, r) }
  P(1307, 0, x)
  P(1307, 0, (x) + 1)
  P(1307, 0, sizeof(x))
}
static void c1308(void) {
  unsigned long s = (unsigned long)-0x123456789ll; one = 1;
  double x[3] = {(double)2147483647, (double)2147483647, (double)2147483647};
  { double r = (double)(--x[idx(1)]); P(1308, 0, r) }
  P(1308, 0, x[1])
}
static void c1309(void) {
  long s = (long)100; one = 1;
  char y[3] = {(char)70000, (char)70000, (char)70000}, *x = y;
  { double r = (double)(x[idx(one)] -= s); P(1309, 0, r) }
  P(1309, 0, x[1])
  P(1309, 0, (x[1]) + 1)
  P(1309, 0, sizeof(x[1]))
}
static void c1310(void) {
  unsigned long s = (unsigned long)127; one = 1;
  unsigned short y = (unsigned short)-0x123456789ll, *z = &y, **x = &z;
  { int r = (int)(**x &= s); P(1310, 0, r) }
  P(1310, 0, **x)
}
static void c1311(void) {
  unsigned char s = (unsigned char)-70000; one = 1;
  float y = (float)2147483647, *x = &y;
  { double r = (double)(*x = s); P(1311, 0, r) }
  P(1311, 0, *x)
}
static void c1312(void) {
  signed char s = (signed char)-1; one = 1;
  struct { int p : 3; int f : 5; unsigned q : 2; } x = {1, (int)-129, 1};
  { float r = (float)(x.f += s + one); P(1312, 0, r) }
  P(1312, 0, x.f)
  P(1312, 0, x.p + x.q * 10)
}
static void c1313(void) {
  long long s = (long long)3; one = 1;
  struct { char c; float f; char e; } x = {1, (float)-0x123456789ll, 2};
  { double r = (double)((x.f)--); P(1313, 0, r) }
  P(1313, 0, x.f)
  P(1313, 0, x.c + x.e)
}
static void c1314(void) {
  double s = (double)3; one = 1;
  int y[3] = {(int)90, (int)90, (int)90}, *x = y;
  { unsigned r = (unsigned)(x[idx(one)] -= s); P(1314, 0, r) }
  P(1314, 0, x[1])
}
static void c1315(void) {
  int s = (int)3; one = 1;
  struct { unsigned p : 3; _Bool f : 1; unsigned q : 2; } x = {1, (_Bool)1, 1};
  { double r = (double)(x.f *= s + one); P(1315, 0, r) }
  P(1315, 0, x.f)
  P(1315, 0, x.p + x.q * 10)
}
static void c1316(void) {
  signed char s = (signed char)0; one = 1;
  struct { short c; struct { char h; _Bool f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (_Bool)0x123456789ll;
  { long long r = (long long)(++x->n[idx(1)].f[one]); P(1316, 0, r) }
  P(1316, 0, y.n[1].f[1])
}
static void c1317(void) {
  _Bool s = (_Bool)0; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)0x123456789ll, 1};
  { long long r = (long long)((x.f)--); P(1317, 0, r) }
  P(1317, 0, x.f)
  P(1317, 0, x.p + x.q * 10)
}
static void c1318(void) {
  unsigned s = (unsigned)-0x123456789ll; one = 1;
  unsigned char y[3] = {(unsigned char)70000, (unsigned char)70000, (unsigned char)70000}, *x = y;
  { long long r = (long long)(x[idx(one)] |= s * 1); P(1318, 0, r) }
  P(1318, 0, x[1])
  P(1318, 0, (x[1]) + 1)
  P(1318, 0, sizeof(x[1]))
}
static void c1319(void) {
  unsigned long s = (unsigned long)0; one = 1;
  unsigned y[3] = {(unsigned)200, (unsigned)200, (unsigned)200}, *x = y;
  { int r = (int)(x[idx(one)] >>= s); P(1319, 0, r) }
  P(1319, 0, x[1])
}
static void c1320(void) {
  unsigned long long s = (unsigned long long)70000; one = 1;
  static float x; x = (float)100;
  { double r = (double)((x)--); P(1320, 0, r) }
  P(1320, 0, x)
}
static void c1321(void) {
  unsigned char s = (unsigned char)11; one = 1;
  unsigned long x = (unsigned long)100;
  { double r = (double)(x *= s * 1); P(1321, 0, r) }
  P(1321, 0, x)
}
static void c1322(void) {
  signed char s = (signed char)7; one = 1;
  float y[3] = {(float)2147483647, (float)2147483647, (float)2147483647}, *x = y;
  { double r = (double)((x[idx(one)])++); P(1322, 0, r) }
  P(1322, 0, x[1])
}
static void c1323(void) {
  signed char s = (signed char)70000; one = 1;
  static short x; x = (short)-70000;
  { unsigned r = (unsigned)(x -= s); P(1323, 0, r) }
  P(1323, 0, x)
  P(1323, 0, (x) + 1)
  P(1323, 0, sizeof(x))
}
static void c1324(void) {
  float s = (float)2; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)1, 1};
  { long long r = (long long)(x.f += s + one); P(1324, 0, r) }
  P(1324, 0, x.f)
  P(1324, 0, x.p + x.q * 10)
  P(1324, 0, ((int)x.f) + 1)
  P(1324, 0, sizeof(x))
}
static void c1325(void) {
  unsigned long s = (unsigned long)70000; one = 1;
  unsigned long y[4] = {(unsigned long)1, (unsigned long)1, (unsigned long)1, 1}, *x = y;
  { int r = (int)(*x++ |= s * 1); P(1325, 0, r) }
  P(1325, 0, y[0])
  P(1325, 0, x - y)
  P(1325, 0, y[1])
  P(1325, 0, (y[0]) + 1)
  P(1325, 0, sizeof(y[0]))
}
static void c1326(void) {
  float s = (float)-100; one = 1;
  struct { char c; double f; char e; } x = {1, (double)-100, 2};
  { double r = (double)(x.f -= s); P(1326, 0, r) }
  P(1326, 0, x.f)
  P(1326, 0, x.c + x.e)
  P(1326, 0, (x.f) + 1)
  P(1326, 0, sizeof(x.f))
}
static void c1327(void) {
  _Bool s = (_Bool)-70000; one = 1;
  unsigned long long y = (unsigned long long)-1, *z = &y, **x = &z;
  { double r = (double)(**x &= s); P(1327, 0, r) }
  P(1327, 0, **x)
}
static void c1328(void) {
  unsigned s = (unsigned)3; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)0, 1};
  { int r = (int)(x.f /= s + one); P(1328, 0, r) }
  P(1328, 0, x.f)
  P(1328, 0, x.p + x.q * 10)
  P(1328, 0, ((int)x.f) + 1)
  P(1328, 0, sizeof(x))
}
static void c1329(void) {
  int s = (int)100; one = 1;
  struct { short c; struct { char h; double f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (double)200;
  { double r = (double)((x->n[idx(1)].f[one])--); P(1329, 0, r) }
  P(1329, 0, y.n[1].f[1])
  P(1329, 0, (y.n[1].f[1]) + 1)
  P(1329, 0, sizeof(y.n[1].f[1]))
}
static void c1330(void) {
  int s = (int)2; one = 1;
  struct { short c; struct { char h; short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (short)0x123456789ll;
  { long long r = (long long)(x->n[idx(1)].f[one] >>= s); P(1330, 0, r) }
  P(1330, 0, y.n[1].f[1])
  P(1330, 0, (y.n[1].f[1]) + 1)
  P(1330, 0, sizeof(y.n[1].f[1]))
}
static void c1331(void) {
  double s = (double)3; one = 1;
  unsigned long long y[3] = {(unsigned long long)1, (unsigned long long)1, (unsigned long long)1}, *x = y;
  { float r = (float)(x[idx(one)] /= s * 1); P(1331, 0, r) }
  P(1331, 0, x[1])
}
static void c1332(void) {
  unsigned char s = (unsigned char)1; one = 1;
  long long x[3] = {(long long)30000, (long long)30000, (long long)30000};
  { unsigned char r = (unsigned char)(x[idx(1)] >>= s); P(1332, 0, r) }
  P(1332, 0, x[1])
}
static void c1333(void) {
  signed char s = (signed char)-129; one = 1;
  static float x; x = (float)123456789;
  { double r = (double)(++x); P(1333, 0, r) }
  P(1333, 0, x)
}
static void c1334(void) {
  unsigned s = (unsigned)3; one = 1;
  double x = (double)100;
  { double r = (double)(x /= s); P(1334, 0, r) }
  P(1334, 0, x)
}
static void c1335(void) {
  short s = (short)1; one = 1;
  struct { int p : 3; int f : 17; unsigned q : 2; } x = {1, (int)2147483647, 1};
  { int r = (int)(--x.f); P(1335, 0, r) }
  P(1335, 0, x.f)
  P(1335, 0, x.p + x.q * 10)
}
static void c1336(void) {
  double s = (double)100; one = 1;
  double y[4] = {(double)30000, (double)30000, (double)30000, 1}, *x = y;
  { double r = (double)((*x++)++); P(1336, 0, r) }
  P(1336, 0, y[0])
  P(1336, 0, x - y)
  P(1336, 0, y[1])
}
static void c1337(void) {
  short s = (short)100; one = 1;
  struct { short c; struct { char h; long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (long)-1;
  { long long r = (long long)(x->n[idx(1)].f[one] %= s); P(1337, 0, r) }
  P(1337, 0, y.n[1].f[1])
}
static void c1338(void) {
  char s = (char)-0x123456789ll; one = 1;
  struct { char c; char f; char e; } x = {1, (char)-0x123456789ll, 2};
  { long long r = (long long)(x.f |= s); P(1338, 0, r) }
  P(1338, 0, x.f)
  P(1338, 0, x.c + x.e)
  P(1338, 0, (x.f) + 1)
  P(1338, 0, sizeof(x.f))
}
static void c1339(void) {
  unsigned long s = (unsigned long)123456789; one = 1;
  struct { unsigned p : 3; unsigned f : 31; unsigned q : 2; } x = {1, (unsigned)3, 1};
  { float r = (float)(--x.f); P(1339, 0, r) }
  P(1339, 0, x.f)
  P(1339, 0, x.p + x.q * 10)
}
static void c1340(void) {
  float s = (float)2; one = 1;
  struct { short c; struct { char h; long long f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (long long)1;
  { unsigned r = (unsigned)(x->n[idx(1)].f[one] = s * 1); P(1340, 0, r) }
  P(1340, 0, y.n[1].f[1])
  P(1340, 0, (y.n[1].f[1]) + 1)
  P(1340, 0, sizeof(y.n[1].f[1]))
}
static void c1341(void) {
  unsigned s = (unsigned)3; one = 1;
  struct { char c; short f; char e; } x = {1, (short)123456789, 2};
  { unsigned char r = (unsigned char)(x.f >>= s); P(1341, 0, r) }
  P(1341, 0, x.f)
  P(1341, 0, x.c + x.e)
}
static void c1342(void) {
  unsigned long long s = (unsigned long long)0x123456789ll; one = 1;
  unsigned char y[4] = {(unsigned char)7, (unsigned char)7, (unsigned char)7, 1}, *x = y;
  { int r = (int)(*x++ = s * 1); P(1342, 0, r) }
  P(1342, 0, y[0])
  P(1342, 0, x - y)
  P(1342, 0, y[1])
}
static void c1343(void) {
  unsigned long s = (unsigned long)200; one = 1;
  struct { unsigned p : 3; _Bool f : 1; unsigned q : 2; } x = {1, (_Bool)7, 1};
  { int r = (int)(x.f |= s); P(1343, 0, r) }
  P(1343, 0, x.f)
  P(1343, 0, x.p + x.q * 10)
  P(1343, 0, ((int)x.f) + 1)
  P(1343, 0, sizeof(x))
}
static void c1344(void) {
  long s = (long)-0x123456789ll; one = 1;
  signed char x[3] = {(signed char)200, (signed char)200, (signed char)200};
  { unsigned char r = (unsigned char)(--x[idx(1)]); P(1344, 0, r) }
  P(1344, 0, x[1])
}
static void c1345(void) {
  long long s = (long long)0; one = 1;
  struct { unsigned p : 3; unsigned f : 7; unsigned q : 2; } x = {1, (unsigned)1, 1};
  { unsigned r = (unsigned)(x.f >>= s); P(1345, 0, r) }
  P(1345, 0, x.f)
  P(1345, 0, x.p + x.q * 10)
}
static void c1346(void) {
  double s = (double)-70000; one = 1;
  static double x; x = (double)-1;
  { double r = (double)(--x); P(1346, 0, r) }
  P(1346, 0, x)
}
static void c1347(void) {
  unsigned char s = (unsigned char)100; one = 1;
  signed char y = (signed char)1, *z = &y, **x = &z;
  { unsigned char r = (unsigned char)((**x)++); P(1347, 0, r) }
  P(1347, 0, **x)
  P(1347, 0, (**x) + 1)
  P(1347, 0, sizeof(**x))
}
static void c1348(void) {
  long long s = (long long)70000; one = 1;
  static long x; x = (long)127;
  { float r = (float)(x -= s); P(1348, 0, r) }
  P(1348, 0, x)
}
static void c1349(void) {
  double s = (double)2; one = 1;
  struct { char c; unsigned long f; char e; } x = {1, (unsigned long)1, 2};
  { int r = (int)(++x.f); P(1349, 0, r) }
  P(1349, 0, x.f)
  P(1349, 0, x.c + x.e)
}
static void c1350(void) {
  unsigned s = (unsigned)30000; one = 1;
  struct { char c; unsigned long f; char e; } x = {1, (unsigned long)-129, 2};
  { long long r = (long long)(x.f ^= s); P(1350, 0, r) }
  P(1350, 0, x.f)
  P(1350, 0, x.c + x.e)
  P(1350, 0, (x.f) + 1)
  P(1350, 0, sizeof(x.f))
}
static void c1351(void) {
  float s = (float)3; one = 1;
  static unsigned long long x; x = (unsigned long long)5;
  { float r = (float)((x)--); P(1351, 0, r) }
  P(1351, 0, x)
  P(1351, 0, (x) + 1)
  P(1351, 0, sizeof(x))
}
static void c1352(void) {
  int s = (int)7; one = 1;
  short y = (short)127, *x = &y;
  { float r = (float)(*x %= s); P(1352, 0, r) }
  P(1352, 0, *x)
}
static void c1353(void) {
  short s = (short)0x123456789ll; one = 1;
  _Bool y = (_Bool)100, *z = &y, **x = &z;
  { double r = (double)(++**x); P(1353, 0, r) }
  P(1353, 0, **x)
}
static void c1354(void) {
  float s = (float)5; one = 1;
  struct { char c; float f; char e; } x = {1, (float)7, 2};
  { double r = (double)(x.f *= s); P(1354, 0, r) }
  P(1354, 0, x.f)
  P(1354, 0, x.c + x.e)
  P(1354, 0, (x.f) + 1)
  P(1354, 0, sizeof(x.f))
}
static void c1355(void) {
  int s = (int)-0x123456789ll; one = 1;
  double y[4] = {(double)0x123456789ll, (double)0x123456789ll, (double)0x123456789ll, 1}, *x = y;
  { double r = (double)((*x++)--); P(1355, 0, r) }
  P(1355, 0, y[0])
  P(1355, 0, x - y)
  P(1355, 0, y[1])
}
static void c1356(void) {
  double s = (double)2; one = 1;
  long long y[3] = {(long long)90, (long long)90, (long long)90}, *x = y;
  { float r = (float)(x[idx(one)] -= s); P(1356, 0, r) }
  P(1356, 0, x[1])
  P(1356, 0, (x[1]) + 1)
  P(1356, 0, sizeof(x[1]))
}
static void c1357(void) {
  double s = (double)3; one = 1;
  struct { short c; struct { char h; int f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (int)1;
  { double r = (double)(x->n[idx(1)].f[one] = s); P(1357, 0, r) }
  P(1357, 0, y.n[1].f[1])
}
static void c1358(void) {
  signed char s = (signed char)3; one = 1;
  struct { char c; unsigned char f; char e; } x = {1, (unsigned char)5, 2};
  { unsigned char r = (unsigned char)(x.f <<= s); P(1358, 0, r) }
  P(1358, 0, x.f)
  P(1358, 0, x.c + x.e)
}
static void c1359(void) {
  float s = (float)-70000; one = 1;
  float y[3] = {(float)-70000, (float)-70000, (float)-70000}, *x = y;
  { double r = (double)((x[idx(one)])++); P(1359, 0, r) }
  P(1359, 0, x[1])
  P(1359, 0, (x[1]) + 1)
  P(1359, 0, sizeof(x[1]))
}
static void c1360(void) {
  int s = (int)2; one = 1;
  struct { unsigned p : 3; _Bool f : 1; unsigned q : 2; } x = {1, (_Bool)1, 1};
  { int r = (int)(++x.f); P(1360, 0, r) }
  P(1360, 0, x.f)
  P(1360, 0, x.p + x.q * 10)
  P(1360, 0, ((int)x.f) + 1)
  P(1360, 0, sizeof(x))
}
static void c1361(void) {
  short s = (short)-100; one = 1;
  struct { short c; struct { char h; signed char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (signed char)1;
  { double r = (double)(x->n[idx(1)].f[one] |= s); P(1361, 0, r) }
  P(1361, 0, y.n[1].f[1])
}
static void c1362(void) {
  _Bool s = (_Bool)30000; one = 1;
  struct { short p : 3; short f : 9; unsigned q : 2; } x = {1, (short)3, 1};
  { float r = (float)(x.f &= s); P(1362, 0, r) }
  P(1362, 0, x.f)
  P(1362, 0, x.p + x.q * 10)
  P(1362, 0, ((int)x.f) + 1)
  P(1362, 0, sizeof(x))
}
static void c1363(void) {
  unsigned short s = (unsigned short)-5; one = 1;
  char y = (char)-129, *z = &y, **x = &z;
  { long long r = (long long)(**x /= s + one); P(1363, 0, r) }
  P(1363, 0, **x)
  P(1363, 0, (**x) + 1)
  P(1363, 0, sizeof(**x))
}
static void c1364(void) {
  unsigned long long s = (unsigned long long)3; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)-100, 1};
  { long long r = (long long)(x.f /= s); P(1364, 0, r) }
  P(1364, 0, x.f)
  P(1364, 0, x.p + x.q * 10)
}
static void c1365(void) {
  short s = (short)0; one = 1;
  struct { char c; _Bool f; char e; } x = {1, (_Bool)0, 2};
  { int r = (int)(x.f -= s); P(1365, 0, r) }
  P(1365, 0, x.f)
  P(1365, 0, x.c + x.e)
}
static void c1366(void) {
  short s = (short)70000; one = 1;
  unsigned long y[4] = {(unsigned long)-100, (unsigned long)-100, (unsigned long)-100, 1}, *x = y;
  { double r = (double)(*x++ &= s); P(1366, 0, r) }
  P(1366, 0, y[0])
  P(1366, 0, x - y)
  P(1366, 0, y[1])
  P(1366, 0, (y[0]) + 1)
  P(1366, 0, sizeof(y[0]))
}
static void c1367(void) {
  unsigned long long s = (unsigned long long)-129; one = 1;
  static _Bool x; x = (_Bool)-100;
  { unsigned r = (unsigned)(x = s); P(1367, 0, r) }
  P(1367, 0, x)
}
static void c1368(void) {
  _Bool s = (_Bool)100; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)-129, 1};
  { long long r = (long long)(x.f -= s + one); P(1368, 0, r) }
  P(1368, 0, x.f)
  P(1368, 0, x.p + x.q * 10)
}
static void c1369(void) {
  char s = (char)-70000; one = 1;
  short y = (short)123456789, *z = &y, **x = &z;
  { unsigned r = (unsigned)(**x ^= s); P(1369, 0, r) }
  P(1369, 0, **x)
  P(1369, 0, (**x) + 1)
  P(1369, 0, sizeof(**x))
}
static void c1370(void) {
  long long s = (long long)3; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)-129, 1};
  { unsigned r = (unsigned)(x.f >>= s); P(1370, 0, r) }
  P(1370, 0, x.f)
  P(1370, 0, x.p + x.q * 10)
}
static void c1371(void) {
  unsigned long s = (unsigned long)-129; one = 1;
  struct { unsigned p : 3; unsigned f : 31; unsigned q : 2; } x = {1, (unsigned)70000, 1};
  { double r = (double)((x.f)--); P(1371, 0, r) }
  P(1371, 0, x.f)
  P(1371, 0, x.p + x.q * 10)
  P(1371, 0, ((int)x.f) + 1)
  P(1371, 0, sizeof(x))
}
static void c1372(void) {
  unsigned short s = (unsigned short)2147483647; one = 1;
  struct { long long p : 3; long long f : 40; unsigned q : 2; } x = {1, (long long)-0x123456789ll, 1};
  { long long r = (long long)(--x.f); P(1372, 0, r) }
  P(1372, 0, x.f)
  P(1372, 0, x.p + x.q * 10)
}
static void c1373(void) {
  signed char s = (signed char)-100; one = 1;
  struct { short p : 3; short f : 9; unsigned q : 2; } x = {1, (short)-1, 1};
  { unsigned char r = (unsigned char)(++x.f); P(1373, 0, r) }
  P(1373, 0, x.f)
  P(1373, 0, x.p + x.q * 10)
  P(1373, 0, ((int)x.f) + 1)
  P(1373, 0, sizeof(x))
}
static void c1374(void) {
  int s = (int)-5; one = 1;
  short y = (short)-0x123456789ll, *z = &y, **x = &z;
  { long long r = (long long)(**x /= s + one); P(1374, 0, r) }
  P(1374, 0, **x)
}
static void c1375(void) {
  signed char s = (signed char)-70000; one = 1;
  double y[3] = {(double)127, (double)127, (double)127}, *x = y;
  { double r = (double)(x[idx(one)] = s * 1); P(1375, 0, r) }
  P(1375, 0, x[1])
  P(1375, 0, (x[1]) + 1)
  P(1375, 0, sizeof(x[1]))
}
static void c1376(void) {
  unsigned long s = (unsigned long)11; one = 1;
  struct { char c; _Bool f; char e; } x = {1, (_Bool)100, 2};
  { int r = (int)(x.f *= s); P(1376, 0, r) }
  P(1376, 0, x.f)
  P(1376, 0, x.c + x.e)
}
static void c1377(void) {
  _Bool s = (_Bool)123456789; one = 1;
  double y = (double)-70000, *z = &y, **x = &z;
  { double r = (double)(++**x); P(1377, 0, r) }
  P(1377, 0, **x)
}
static void c1378(void) {
  float s = (float)3; one = 1;
  long y = (long)5, *x = &y;
  { unsigned char r = (unsigned char)((*x)--); P(1378, 0, r) }
  P(1378, 0, *x)
  P(1378, 0, (*x) + 1)
  P(1378, 0, sizeof(*x))
}
static void c1379(void) {
  double s = (double)2; one = 1;
  struct { short c; struct { char h; _Bool f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (_Bool)20;
  { unsigned char r = (unsigned char)(x->n[idx(1)].f[one] *= s); P(1379, 0, r) }
  P(1379, 0, y.n[1].f[1])
  P(1379, 0, (y.n[1].f[1]) + 1)
  P(1379, 0, sizeof(y.n[1].f[1]))
}
static void c1380(void) {
  unsigned long long s = (unsigned long long)100; one = 1;
  _Bool y = (_Bool)0, *z = &y, **x = &z;
  { int r = (int)(**x /= s); P(1380, 0, r) }
  P(1380, 0, **x)
}
static void c1381(void) {
  double s = (double)3; one = 1;
  _Bool y[4] = {(_Bool)1, (_Bool)1, (_Bool)1, 1}, *x = y;
  { double r = (double)(++(*x++)); P(1381, 0, r) }
  P(1381, 0, y[0])
  P(1381, 0, x - y)
  P(1381, 0, y[1])
}
static void c1382(void) {
  unsigned short s = (unsigned short)2147483647; one = 1;
  static long x; x = (long)0;
  { float r = (float)(x &= s); P(1382, 0, r) }
  P(1382, 0, x)
}
static void c1383(void) {
  long s = (long)5; one = 1;
  static unsigned x; x = (unsigned)3;
  { int r = (int)(x *= s); P(1383, 0, r) }
  P(1383, 0, x)
  P(1383, 0, (x) + 1)
  P(1383, 0, sizeof(x))
}
static void c1384(void) {
  _Bool s = (_Bool)0; one = 1;
  struct { short c; struct { char h; unsigned char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned char)7;
  { long long r = (long long)(x->n[idx(1)].f[one] >>= s); P(1384, 0, r) }
  P(1384, 0, y.n[1].f[1])
}
static void c1385(void) {
  float s = (float)3; one = 1;
  float y[3] = {(float)-1, (float)-1, (float)-1}, *x = y;
  { double r = (double)(x[idx(one)] = s); P(1385, 0, r) }
  P(1385, 0, x[1])
  P(1385, 0, (x[1]) + 1)
  P(1385, 0, sizeof(x[1]))
}
static void c1386(void) {
  int s = (int)100; one = 1;
  double x[3] = {(double)0x123456789ll, (double)0x123456789ll, (double)0x123456789ll};
  { double r = (double)((x[idx(1)])--); P(1386, 0, r) }
  P(1386, 0, x[1])
}
static void c1387(void) {
  double s = (double)2147483647; one = 1;
  float y[4] = {(float)2147483647, (float)2147483647, (float)2147483647, 1}, *x = y;
  { double r = (double)((*x++)--); P(1387, 0, r) }
  P(1387, 0, y[0])
  P(1387, 0, x - y)
  P(1387, 0, y[1])
}
static void c1388(void) {
  double s = (double)2; one = 1;
  struct { char c; short f; char e; } x = {1, (short)20, 2};
  { unsigned r = (unsigned)(x.f *= s + one); P(1388, 0, r) }
  P(1388, 0, x.f)
  P(1388, 0, x.c + x.e)
}
static void c1389(void) {
  long long s = (long long)127; one = 1;
  float y[3] = {(float)100, (float)100, (float)100}, *x = y;
  { double r = (double)(x[idx(one)] += s); P(1389, 0, r) }
  P(1389, 0, x[1])
}
static void c1390(void) {
  unsigned long long s = (unsigned long long)127; one = 1;
  unsigned long y = (unsigned long)3, *z = &y, **x = &z;
  { int r = (int)((**x)++); P(1390, 0, r) }
  P(1390, 0, **x)
}
static void c1391(void) {
  int s = (int)3; one = 1;
  struct { unsigned p : 3; _Bool f : 1; unsigned q : 2; } x = {1, (_Bool)1, 1};
  { float r = (float)((x.f)++); P(1391, 0, r) }
  P(1391, 0, x.f)
  P(1391, 0, x.p + x.q * 10)
}
static void c1392(void) {
  unsigned short s = (unsigned short)100; one = 1;
  struct { char c; double f; char e; } x = {1, (double)123456789, 2};
  { double r = (double)(x.f /= s + one); P(1392, 0, r) }
  P(1392, 0, x.f)
  P(1392, 0, x.c + x.e)
}
static void c1393(void) {
  unsigned char s = (unsigned char)7; one = 1;
  int y[4] = {(int)0x123456789ll, (int)0x123456789ll, (int)0x123456789ll, 1}, *x = y;
  { int r = (int)(*x++ /= s * 1); P(1393, 0, r) }
  P(1393, 0, y[0])
  P(1393, 0, x - y)
  P(1393, 0, y[1])
}
static void c1394(void) {
  float s = (float)2; one = 1;
  long long x = (long long)20;
  { double r = (double)((x)--); P(1394, 0, r) }
  P(1394, 0, x)
  P(1394, 0, (x) + 1)
  P(1394, 0, sizeof(x))
}
static void c1395(void) {
  double s = (double)11; one = 1;
  double y = (double)3, *x = &y;
  { double r = (double)(*x *= s); P(1395, 0, r) }
  P(1395, 0, *x)
}
static void c1396(void) {
  long s = (long)7; one = 1;
  static unsigned short x; x = (unsigned short)1;
  { unsigned char r = (unsigned char)(--x); P(1396, 0, r) }
  P(1396, 0, x)
}
static void c1397(void) {
  long s = (long)-70000; one = 1;
  _Bool y[4] = {(_Bool)-70000, (_Bool)-70000, (_Bool)-70000, 1}, *x = y;
  { unsigned char r = (unsigned char)(*x++ = s + one); P(1397, 0, r) }
  P(1397, 0, y[0])
  P(1397, 0, x - y)
  P(1397, 0, y[1])
}
static void c1398(void) {
  long long s = (long long)2147483647; one = 1;
  struct { int p : 3; int f : 5; unsigned q : 2; } x = {1, (int)30000, 1};
  { double r = (double)(--x.f); P(1398, 0, r) }
  P(1398, 0, x.f)
  P(1398, 0, x.p + x.q * 10)
  P(1398, 0, ((int)x.f) + 1)
  P(1398, 0, sizeof(x))
}
static void c1399(void) {
  float s = (float)1; one = 1;
  unsigned long long x = (unsigned long long)90;
  { unsigned r = (unsigned)(x -= s + one); P(1399, 0, r) }
  P(1399, 0, x)
}
static void c1400(void) {
  double s = (double)3; one = 1;
  char y = (char)20, *x = &y;
  { long long r = (long long)(--*x); P(1400, 0, r) }
  P(1400, 0, *x)
  P(1400, 0, (*x) + 1)
  P(1400, 0, sizeof(*x))
}
static void c1401(void) {
  unsigned short s = (unsigned short)200; one = 1;
  double y[4] = {(double)1, (double)1, (double)1, 1}, *x = y;
  { double r = (double)(*x++ -= s); P(1401, 0, r) }
  P(1401, 0, y[0])
  P(1401, 0, x - y)
  P(1401, 0, y[1])
}
static void c1402(void) {
  unsigned long long s = (unsigned long long)7; one = 1;
  struct { short c; struct { char h; signed char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (signed char)-0x123456789ll;
  { unsigned r = (unsigned)(--x->n[idx(1)].f[one]); P(1402, 0, r) }
  P(1402, 0, y.n[1].f[1])
}
static void c1403(void) {
  short s = (short)0x123456789ll; one = 1;
  struct { short c; struct { char h; short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (short)123456789;
  { double r = (double)(x->n[idx(1)].f[one] |= s); P(1403, 0, r) }
  P(1403, 0, y.n[1].f[1])
}
static void c1404(void) {
  double s = (double)1; one = 1;
  struct { char c; long f; char e; } x = {1, (long)5, 2};
  { unsigned char r = (unsigned char)((x.f)--); P(1404, 0, r) }
  P(1404, 0, x.f)
  P(1404, 0, x.c + x.e)
  P(1404, 0, (x.f) + 1)
  P(1404, 0, sizeof(x.f))
}
static void c1405(void) {
  long s = (long)3; one = 1;
  signed char x = (signed char)1;
  { float r = (float)(x /= s); P(1405, 0, r) }
  P(1405, 0, x)
}
static void c1406(void) {
  float s = (float)2; one = 1;
  char y = (char)1, *z = &y, **x = &z;
  { float r = (float)((**x)--); P(1406, 0, r) }
  P(1406, 0, **x)
}
static void c1407(void) {
  int s = (int)1; one = 1;
  struct { int p : 3; int f : 5; unsigned q : 2; } x = {1, (int)5, 1};
  { long long r = (long long)(x.f += s); P(1407, 0, r) }
  P(1407, 0, x.f)
  P(1407, 0, x.p + x.q * 10)
}
static void c1408(void) {
  double s = (double)100; one = 1;
  struct { char c; float f; char e; } x = {1, (float)100, 2};
  { double r = (double)(x.f /= s); P(1408, 0, r) }
  P(1408, 0, x.f)
  P(1408, 0, x.c + x.e)
  P(1408, 0, (x.f) + 1)
  P(1408, 0, sizeof(x.f))
}
static void c1409(void) {
  signed char s = (signed char)100; one = 1;
  unsigned char y = (unsigned char)-0x123456789ll, *z = &y, **x = &z;
  { unsigned r = (unsigned)(**x %= s); P(1409, 0, r) }
  P(1409, 0, **x)
}
static void c1410(void) {
  float s = (float)2; one = 1;
  unsigned char y = (unsigned char)90, *x = &y;
  { long long r = (long long)(*x -= s * 1); P(1410, 0, r) }
  P(1410, 0, *x)
}
static void c1411(void) {
  unsigned char s = (unsigned char)-1; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)0x123456789ll, 1};
  { float r = (float)(--x.f); P(1411, 0, r) }
  P(1411, 0, x.f)
  P(1411, 0, x.p + x.q * 10)
  P(1411, 0, ((int)x.f) + 1)
  P(1411, 0, sizeof(x))
}
static void c1412(void) {
  long long s = (long long)11; one = 1;
  long long y = (long long)100, *x = &y;
  { unsigned r = (unsigned)(*x *= s); P(1412, 0, r) }
  P(1412, 0, *x)
}
static void c1413(void) {
  float s = (float)2; one = 1;
  long x = (long)5;
  { int r = (int)((x)++); P(1413, 0, r) }
  P(1413, 0, x)
  P(1413, 0, (x) + 1)
  P(1413, 0, sizeof(x))
}
static void c1414(void) {
  float s = (float)2; one = 1;
  struct { unsigned p : 3; unsigned f : 31; unsigned q : 2; } x = {1, (unsigned)90, 1};
  { double r = (double)(x.f -= s * 1); P(1414, 0, r) }
  P(1414, 0, x.f)
  P(1414, 0, x.p + x.q * 10)
}
static void c1415(void) {
  long s = (long)-5; one = 1;
  struct { unsigned p : 3; unsigned f : 7; unsigned q : 2; } x = {1, (unsigned)0, 1};
  { int r = (int)(x.f /= s * 1); P(1415, 0, r) }
  P(1415, 0, x.f)
  P(1415, 0, x.p + x.q * 10)
}
static void c1416(void) {
  unsigned long long s = (unsigned long long)11; one = 1;
  struct { char c; unsigned f; char e; } x = {1, (unsigned)3, 2};
  { float r = (float)(x.f *= s + one); P(1416, 0, r) }
  P(1416, 0, x.f)
  P(1416, 0, x.c + x.e)
}
static void c1417(void) {
  unsigned short s = (unsigned short)-1; one = 1;
  struct { short c; struct { char h; short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (short)7;
  { unsigned r = (unsigned)(x->n[idx(1)].f[one] += s); P(1417, 0, r) }
  P(1417, 0, y.n[1].f[1])
}
static void c1418(void) {
  double s = (double)0x123456789ll; one = 1;
  struct { char c; float f; char e; } x = {1, (float)200, 2};
  { double r = (double)(x.f += s); P(1418, 0, r) }
  P(1418, 0, x.f)
  P(1418, 0, x.c + x.e)
  P(1418, 0, (x.f) + 1)
  P(1418, 0, sizeof(x.f))
}
static void c1419(void) {
  _Bool s = (_Bool)100; one = 1;
  double x[3] = {(double)-129, (double)-129, (double)-129};
  { double r = (double)(x[idx(1)] += s); P(1419, 0, r) }
  P(1419, 0, x[1])
}
static void c1420(void) {
  float s = (float)2; one = 1;
  int x[3] = {(int)20, (int)20, (int)20};
  { float r = (float)(x[idx(1)] /= s + one); P(1420, 0, r) }
  P(1420, 0, x[1])
}
static void c1421(void) {
  unsigned s = (unsigned)100; one = 1;
  unsigned char y = (unsigned char)1, *z = &y, **x = &z;
  { float r = (float)((**x)++); P(1421, 0, r) }
  P(1421, 0, **x)
}
static void c1422(void) {
  long long s = (long long)-5; one = 1;
  struct { unsigned p : 3; unsigned f : 7; unsigned q : 2; } x = {1, (unsigned)2147483647, 1};
  { float r = (float)(x.f %= s); P(1422, 0, r) }
  P(1422, 0, x.f)
  P(1422, 0, x.p + x.q * 10)
}
static void c1423(void) {
  float s = (float)2; one = 1;
  short y = (short)20, *x = &y;
  { int r = (int)(*x += s); P(1423, 0, r) }
  P(1423, 0, *x)
}
static void c1424(void) {
  double s = (double)3; one = 1;
  static float x; x = (float)-100;
  { double r = (double)(x /= s); P(1424, 0, r) }
  P(1424, 0, x)
  P(1424, 0, (x) + 1)
  P(1424, 0, sizeof(x))
}
static void c1425(void) {
  float s = (float)1; one = 1;
  unsigned long long x[3] = {(unsigned long long)20, (unsigned long long)20, (unsigned long long)20};
  { int r = (int)((x[idx(1)])++); P(1425, 0, r) }
  P(1425, 0, x[1])
  P(1425, 0, (x[1]) + 1)
  P(1425, 0, sizeof(x[1]))
}
static void c1426(void) {
  short s = (short)-5; one = 1;
  struct { short c; struct { char h; double f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (double)100;
  { double r = (double)(x->n[idx(1)].f[one] /= s); P(1426, 0, r) }
  P(1426, 0, y.n[1].f[1])
  P(1426, 0, (y.n[1].f[1]) + 1)
  P(1426, 0, sizeof(y.n[1].f[1]))
}
static void c1427(void) {
  int s = (int)3; one = 1;
  struct { unsigned p : 3; _Bool f : 1; unsigned q : 2; } x = {1, (_Bool)1, 1};
  { long long r = (long long)(x.f += s); P(1427, 0, r) }
  P(1427, 0, x.f)
  P(1427, 0, x.p + x.q * 10)
  P(1427, 0, ((int)x.f) + 1)
  P(1427, 0, sizeof(x))
}
static void c1428(void) {
  int s = (int)200; one = 1;
  struct { short c; struct { char h; double f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (double)-70000;
  { double r = (double)((x->n[idx(1)].f[one])++); P(1428, 0, r) }
  P(1428, 0, y.n[1].f[1])
  P(1428, 0, (y.n[1].f[1]) + 1)
  P(1428, 0, sizeof(y.n[1].f[1]))
}
static void c1429(void) {
  int s = (int)-129; one = 1;
  unsigned char y = (unsigned char)30000, *x = &y;
  { float r = (float)((*x)--); P(1429, 0, r) }
  P(1429, 0, *x)
}
static void c1430(void) {
  unsigned long long s = (unsigned long long)-3; one = 1;
  unsigned long long y[4] = {(unsigned long long)7, (unsigned long long)7, (unsigned long long)7, 1}, *x = y;
  { double r = (double)(*x++ *= s); P(1430, 0, r) }
  P(1430, 0, y[0])
  P(1430, 0, x - y)
  P(1430, 0, y[1])
  P(1430, 0, (y[0]) + 1)
  P(1430, 0, sizeof(y[0]))
}
static void c1431(void) {
  long s = (long)3; one = 1;
  long y[4] = {(long)100, (long)100, (long)100, 1}, *x = y;
  { int r = (int)(*x++ ^= s + one); P(1431, 0, r) }
  P(1431, 0, y[0])
  P(1431, 0, x - y)
  P(1431, 0, y[1])
  P(1431, 0, (y[0]) + 1)
  P(1431, 0, sizeof(y[0]))
}
static void c1432(void) {
  unsigned short s = (unsigned short)-5; one = 1;
  struct { short c; struct { char h; signed char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (signed char)200;
  { float r = (float)(x->n[idx(1)].f[one] %= s); P(1432, 0, r) }
  P(1432, 0, y.n[1].f[1])
}
static void c1433(void) {
  int s = (int)3; one = 1;
  struct { int p : 3; int f : 17; unsigned q : 2; } x = {1, (int)200, 1};
  { unsigned r = (unsigned)(x.f /= s); P(1433, 0, r) }
  P(1433, 0, x.f)
  P(1433, 0, x.p + x.q * 10)
  P(1433, 0, ((int)x.f) + 1)
  P(1433, 0, sizeof(x))
}
static void c1434(void) {
  double s = (double)70000; one = 1;
  struct { char c; float f; char e; } x = {1, (float)100, 2};
  { double r = (double)(x.f += s + one); P(1434, 0, r) }
  P(1434, 0, x.f)
  P(1434, 0, x.c + x.e)
}
static void c1435(void) {
  long long s = (long long)2147483647; one = 1;
  struct { short c; struct { char h; unsigned short f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (unsigned short)200;
  { float r = (float)(--x->n[idx(1)].f[one]); P(1435, 0, r) }
  P(1435, 0, y.n[1].f[1])
  P(1435, 0, (y.n[1].f[1]) + 1)
  P(1435, 0, sizeof(y.n[1].f[1]))
}
static void c1436(void) {
  long s = (long)-0x123456789ll; one = 1;
  int x[3] = {(int)-70000, (int)-70000, (int)-70000};
  { float r = (float)(++x[idx(1)]); P(1436, 0, r) }
  P(1436, 0, x[1])
}
static void c1437(void) {
  float s = (float)3; one = 1;
  double y[3] = {(double)100, (double)100, (double)100}, *x = y;
  { double r = (double)(x[idx(one)] -= s); P(1437, 0, r) }
  P(1437, 0, x[1])
  P(1437, 0, (x[1]) + 1)
  P(1437, 0, sizeof(x[1]))
}
static void c1438(void) {
  double s = (double)3; one = 1;
  char y[3] = {(char)1, (char)1, (char)1}, *x = y;
  { unsigned r = (unsigned)((x[idx(one)])++); P(1438, 0, r) }
  P(1438, 0, x[1])
}
static void c1439(void) {
  double s = (double)5; one = 1;
  struct { char c; double f; char e; } x = {1, (double)7, 2};
  { double r = (double)(x.f *= s); P(1439, 0, r) }
  P(1439, 0, x.f)
  P(1439, 0, x.c + x.e)
}
static void c1440(void) {
  float s = (float)2147483647; one = 1;
  struct { char c; float f; char e; } x = {1, (float)100, 2};
  { double r = (double)(x.f -= s); P(1440, 0, r) }
  P(1440, 0, x.f)
  P(1440, 0, x.c + x.e)
  P(1440, 0, (x.f) + 1)
  P(1440, 0, sizeof(x.f))
}
static void c1441(void) {
  float s = (float)3; one = 1;
  int x[3] = {(int)1, (int)1, (int)1};
  { double r = (double)(x[idx(1)] += s * 1); P(1441, 0, r) }
  P(1441, 0, x[1])
}
static void c1442(void) {
  long long s = (long long)11; one = 1;
  unsigned char x[3] = {(unsigned char)3, (unsigned char)3, (unsigned char)3};
  { int r = (int)(x[idx(1)] *= s); P(1442, 0, r) }
  P(1442, 0, x[1])
  P(1442, 0, (x[1]) + 1)
  P(1442, 0, sizeof(x[1]))
}
static void c1443(void) {
  unsigned long s = (unsigned long)2147483647; one = 1;
  static long long x; x = (long long)2147483647;
  { unsigned char r = (unsigned char)(x |= s + one); P(1443, 0, r) }
  P(1443, 0, x)
}
static void c1444(void) {
  _Bool s = (_Bool)0; one = 1;
  struct { unsigned long long p : 3; unsigned long long f : 33; unsigned q : 2; } x = {1, (unsigned long long)7, 1};
  { long long r = (long long)(x.f >>= s); P(1444, 0, r) }
  P(1444, 0, x.f)
  P(1444, 0, x.p + x.q * 10)
}
static void c1445(void) {
  unsigned long s = (unsigned long)3; one = 1;
  double y = (double)123456789, *z = &y, **x = &z;
  { double r = (double)(**x = s * 1); P(1445, 0, r) }
  P(1445, 0, **x)
}
static void c1446(void) {
  signed char s = (signed char)7; one = 1;
  signed char x[3] = {(signed char)0, (signed char)0, (signed char)0};
  { int r = (int)(x[idx(1)] %= s); P(1446, 0, r) }
  P(1446, 0, x[1])
  P(1446, 0, (x[1]) + 1)
  P(1446, 0, sizeof(x[1]))
}
static void c1447(void) {
  unsigned short s = (unsigned short)30000; one = 1;
  unsigned short y = (unsigned short)-0x123456789ll, *z = &y, **x = &z;
  { float r = (float)((**x)--); P(1447, 0, r) }
  P(1447, 0, **x)
}
static void c1448(void) {
  double s = (double)200; one = 1;
  static float x; x = (float)123456789;
  { double r = (double)(x += s); P(1448, 0, r) }
  P(1448, 0, x)
  P(1448, 0, (x) + 1)
  P(1448, 0, sizeof(x))
}
static void c1449(void) {
  unsigned s = (unsigned)100; one = 1;
  unsigned x[3] = {(unsigned)-129, (unsigned)-129, (unsigned)-129};
  { float r = (float)(x[idx(1)] /= s); P(1449, 0, r) }
  P(1449, 0, x[1])
}
static void c1450(void) {
  double s = (double)11; one = 1;
  float y = (float)100, *z = &y, **x = &z;
  { double r = (double)(**x *= s + one); P(1450, 0, r) }
  P(1450, 0, **x)
}
static void c1451(void) {
  double s = (double)127; one = 1;
  float y[4] = {(float)-70000, (float)-70000, (float)-70000, 1}, *x = y;
  { double r = (double)(*x++ += s); P(1451, 0, r) }
  P(1451, 0, y[0])
  P(1451, 0, x - y)
  P(1451, 0, y[1])
  P(1451, 0, (y[0]) + 1)
  P(1451, 0, sizeof(y[0]))
}
static void c1452(void) {
  float s = (float)1; one = 1;
  int x[3] = {(int)90, (int)90, (int)90};
  { double r = (double)(x[idx(1)] -= s + one); P(1452, 0, r) }
  P(1452, 0, x[1])
}
static void c1453(void) {
  _Bool s = (_Bool)127; one = 1;
  unsigned long x[3] = {(unsigned long)-100, (unsigned long)-100, (unsigned long)-100};
  { unsigned char r = (unsigned char)((x[idx(1)])++); P(1453, 0, r) }
  P(1453, 0, x[1])
  P(1453, 0, (x[1]) + 1)
  P(1453, 0, sizeof(x[1]))
}
static void c1454(void) {
  int s = (int)2; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)20, 1};
  { float r = (float)(--x.f); P(1454, 0, r) }
  P(1454, 0, x.f)
  P(1454, 0, x.p + x.q * 10)
}
static void c1455(void) {
  unsigned short s = (unsigned short)0; one = 1;
  _Bool y[3] = {(_Bool)0, (_Bool)0, (_Bool)0}, *x = y;
  { unsigned char r = (unsigned char)(x[idx(one)] -= s); P(1455, 0, r) }
  P(1455, 0, x[1])
}
static void c1456(void) {
  unsigned long s = (unsigned long)3; one = 1;
  char x[3] = {(char)-70000, (char)-70000, (char)-70000};
  { long long r = (long long)(x[idx(1)] >>= s); P(1456, 0, r) }
  P(1456, 0, x[1])
}
static void c1457(void) {
  unsigned short s = (unsigned short)-1; one = 1;
  struct { int p : 3; int f : 17; unsigned q : 2; } x = {1, (int)0x123456789ll, 1};
  { long long r = (long long)(x.f &= s); P(1457, 0, r) }
  P(1457, 0, x.f)
  P(1457, 0, x.p + x.q * 10)
}
static void c1458(void) {
  int s = (int)0x123456789ll; one = 1;
  struct { short c; struct { char h; char f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (char)200;
  { unsigned char r = (unsigned char)(x->n[idx(1)].f[one] |= s); P(1458, 0, r) }
  P(1458, 0, y.n[1].f[1])
}
static void c1459(void) {
  signed char s = (signed char)3; one = 1;
  unsigned y[4] = {(unsigned)70000, (unsigned)70000, (unsigned)70000, 1}, *x = y;
  { int r = (int)(*x++ &= s); P(1459, 0, r) }
  P(1459, 0, y[0])
  P(1459, 0, x - y)
  P(1459, 0, y[1])
}
static void c1460(void) {
  _Bool s = (_Bool)1; one = 1;
  char y[4] = {(char)-1, (char)-1, (char)-1, 1}, *x = y;
  { unsigned r = (unsigned)(*x++ -= s); P(1460, 0, r) }
  P(1460, 0, y[0])
  P(1460, 0, x - y)
  P(1460, 0, y[1])
  P(1460, 0, (y[0]) + 1)
  P(1460, 0, sizeof(y[0]))
}
static void c1461(void) {
  unsigned s = (unsigned)100; one = 1;
  signed char y[4] = {(signed char)7, (signed char)7, (signed char)7, 1}, *x = y;
  { long long r = (long long)(*x++ %= s); P(1461, 0, r) }
  P(1461, 0, y[0])
  P(1461, 0, x - y)
  P(1461, 0, y[1])
  P(1461, 0, (y[0]) + 1)
  P(1461, 0, sizeof(y[0]))
}
static void c1462(void) {
  unsigned long long s = (unsigned long long)100; one = 1;
  double y = (double)0, *z = &y, **x = &z;
  { double r = (double)(**x /= s * 1); P(1462, 0, r) }
  P(1462, 0, **x)
  P(1462, 0, (**x) + 1)
  P(1462, 0, sizeof(**x))
}
static void c1463(void) {
  unsigned short s = (unsigned short)-0x123456789ll; one = 1;
  struct { char c; double f; char e; } x = {1, (double)-0x123456789ll, 2};
  { double r = (double)(x.f += s + one); P(1463, 0, r) }
  P(1463, 0, x.f)
  P(1463, 0, x.c + x.e)
}
static void c1464(void) {
  unsigned s = (unsigned)70000; one = 1;
  struct { char c; double f; char e; } x = {1, (double)100, 2};
  { double r = (double)(++x.f); P(1464, 0, r) }
  P(1464, 0, x.f)
  P(1464, 0, x.c + x.e)
  P(1464, 0, (x.f) + 1)
  P(1464, 0, sizeof(x.f))
}
static void c1465(void) {
  signed char s = (signed char)2; one = 1;
  short y[4] = {(short)3, (short)3, (short)3, 1}, *x = y;
  { float r = (float)(*x++ <<= s); P(1465, 0, r) }
  P(1465, 0, y[0])
  P(1465, 0, x - y)
  P(1465, 0, y[1])
}
static void c1466(void) {
  short s = (short)30000; one = 1;
  unsigned long long y[3] = {(unsigned long long)30000, (unsigned long long)30000, (unsigned long long)30000}, *x = y;
  { unsigned r = (unsigned)((x[idx(one)])++); P(1466, 0, r) }
  P(1466, 0, x[1])
  P(1466, 0, (x[1]) + 1)
  P(1466, 0, sizeof(x[1]))
}
static void c1467(void) {
  unsigned s = (unsigned)-1; one = 1;
  unsigned long long y[3] = {(unsigned long long)7, (unsigned long long)7, (unsigned long long)7}, *x = y;
  { unsigned r = (unsigned)(x[idx(one)] -= s + one); P(1467, 0, r) }
  P(1467, 0, x[1])
  P(1467, 0, (x[1]) + 1)
  P(1467, 0, sizeof(x[1]))
}
static void c1468(void) {
  signed char s = (signed char)3; one = 1;
  unsigned long x[3] = {(unsigned long)100, (unsigned long)100, (unsigned long)100};
  { float r = (float)(x[idx(1)] <<= s); P(1468, 0, r) }
  P(1468, 0, x[1])
  P(1468, 0, (x[1]) + 1)
  P(1468, 0, sizeof(x[1]))
}
static void c1469(void) {
  int s = (int)30000; one = 1;
  unsigned char y = (unsigned char)-70000, *x = &y;
  { double r = (double)(*x -= s); P(1469, 0, r) }
  P(1469, 0, *x)
}
static void c1470(void) {
  float s = (float)100; one = 1;
  float x = (float)2147483647;
  { double r = (double)((x)++); P(1470, 0, r) }
  P(1470, 0, x)
}
static void c1471(void) {
  unsigned char s = (unsigned char)-5; one = 1;
  struct { char c; unsigned short f; char e; } x = {1, (unsigned short)200, 2};
  { long long r = (long long)(x.f /= s); P(1471, 0, r) }
  P(1471, 0, x.f)
  P(1471, 0, x.c + x.e)
  P(1471, 0, (x.f) + 1)
  P(1471, 0, sizeof(x.f))
}
static void c1472(void) {
  _Bool s = (_Bool)0x123456789ll; one = 1;
  unsigned y = (unsigned)3, *x = &y;
  { int r = (int)(--*x); P(1472, 0, r) }
  P(1472, 0, *x)
}
static void c1473(void) {
  unsigned long long s = (unsigned long long)7; one = 1;
  unsigned long long x = (unsigned long long)100;
  { int r = (int)(x |= s + one); P(1473, 0, r) }
  P(1473, 0, x)
}
static void c1474(void) {
  unsigned short s = (unsigned short)7; one = 1;
  long x = (long)123456789;
  { unsigned r = (unsigned)(x |= s * 1); P(1474, 0, r) }
  P(1474, 0, x)
  P(1474, 0, (x) + 1)
  P(1474, 0, sizeof(x))
}
static void c1475(void) {
  unsigned long s = (unsigned long)1; one = 1;
  _Bool x[3] = {(_Bool)3, (_Bool)3, (_Bool)3};
  { unsigned r = (unsigned)(x[idx(1)] <<= s); P(1475, 0, r) }
  P(1475, 0, x[1])
}
static void c1476(void) {
  float s = (float)123456789; one = 1;
  struct { short c; struct { char h; double f[2]; } n[2]; } y, *x = &y; memset(&y, 0, sizeof y); y.n[1].f[1] = (double)123456789;
  { double r = (double)(++x->n[idx(1)].f[one]); P(1476, 0, r) }
  P(1476, 0, y.n[1].f[1])
}
static void c1477(void) {
  float s = (float)1; one = 1;
  int x[3] = {(int)90, (int)90, (int)90};
  { double r = (double)(x[idx(1)] -= s + one); P(1477, 0, r) }
  P(1477, 0, x[1])
  P(1477, 0, (x[1]) + 1)
  P(1477, 0, sizeof(x[1]))
}
static void c1478(void) {
  signed char s = (signed char)70000; one = 1;
  float y[4] = {(float)3, (float)3, (float)3, 1}, *x = y;
  { double r = (double)(*x++ += s); P(1478, 0, r) }
  P(1478, 0, y[0])
  P(1478, 0, x - y)
  P(1478, 0, y[1])
}
static void c1479(void) {
  unsigned char s = (unsigned char)2; one = 1;
  _Bool x = (_Bool)127;
  { float r = (float)(x >>= s); P(1479, 0, r) }
  P(1479, 0, x)
}
static void c1480(void) {
  long long s = (long long)3; one = 1;
  struct { char c; double f; char e; } x = {1, (double)0x123456789ll, 2};
  { double r = (double)(x.f = s); P(1480, 0, r) }
  P(1480, 0, x.f)
  P(1480, 0, x.c + x.e)
}
static void c1481(void) {
  float s = (float)3; one = 1;
  struct { char c; int f; char e; } x = {1, (int)5, 2};
  { unsigned r = (unsigned)(x.f += s); P(1481, 0, r) }
  P(1481, 0, x.f)
  P(1481, 0, x.c + x.e)
}
static void c1482(void) {
  unsigned char s = (unsigned char)-3; one = 1;
  unsigned long long x[3] = {(unsigned long long)7, (unsigned long long)7, (unsigned long long)7};
  { int r = (int)(x[idx(1)] *= s); P(1482, 0, r) }
  P(1482, 0, x[1])
}
static void c1483(void) {
  char s = (char)-0x123456789ll; one = 1;
  static long x; x = (long)-0x123456789ll;
  { unsigned char r = (unsigned char)(x &= s); P(1483, 0, r) }
  P(1483, 0, x)
}
static void c1484(void) {
  int s = (int)100; one = 1;
  struct { char c; float f; char e; } x = {1, (float)100, 2};
  { double r = (double)(x.f -= s * 1); P(1484, 0, r) }
  P(1484, 0, x.f)
  P(1484, 0, x.c + x.e)
  P(1484, 0, (x.f) + 1)
  P(1484, 0, sizeof(x.f))
}
static void c1485(void) {
  float s = (float)2; one = 1;
  int y = (int)20, *z = &y, **x = &z;
  { unsigned r = (unsigned)((**x)--); P(1485, 0, r) }
  P(1485, 0, **x)
  P(1485, 0, (**x) + 1)
  P(1485, 0, sizeof(**x))
}
static void c1486(void) {
  int s = (int)-1; one = 1;
  double x = (double)-70000;
  { double r = (double)(x -= s * 1); P(1486, 0, r) }
  P(1486, 0, x)
}
static void c1487(void) {
  float s = (float)3; one = 1;
  _Bool y = (_Bool)5, *z = &y, **x = &z;
  { unsigned r = (unsigned)(**x /= s); P(1487, 0, r) }
  P(1487, 0, **x)
}
static void c1488(void) {
  char s = (char)3; one = 1;
  char y = (char)0x123456789ll, *x = &y;
  { int r = (int)(*x = s * 1); P(1488, 0, r) }
  P(1488, 0, *x)
  P(1488, 0, (*x) + 1)
  P(1488, 0, sizeof(*x))
}
static void c1489(void) {
  unsigned char s = (unsigned char)0x123456789ll; one = 1;
  _Bool y = (_Bool)-0x123456789ll, *x = &y;
  { unsigned char r = (unsigned char)(*x |= s + one); P(1489, 0, r) }
  P(1489, 0, *x)
  P(1489, 0, (*x) + 1)
  P(1489, 0, sizeof(*x))
}
static void c1490(void) {
  unsigned short s = (unsigned short)0; one = 1;
  unsigned long y = (unsigned long)100, *x = &y;
  { double r = (double)(*x <<= s); P(1490, 0, r) }
  P(1490, 0, *x)
  P(1490, 0, (*x) + 1)
  P(1490, 0, sizeof(*x))
}
static void c1491(void) {
  int s = (int)1; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)20, 1};
  { int r = (int)(x.f /= s); P(1491, 0, r) }
  P(1491, 0, x.f)
  P(1491, 0, x.p + x.q * 10)
  P(1491, 0, ((int)x.f) + 1)
  P(1491, 0, sizeof(x))
}
static void c1492(void) {
  double s = (double)11; one = 1;
  float y = (float)100, *x = &y;
  { double r = (double)(*x *= s * 1); P(1492, 0, r) }
  P(1492, 0, *x)
}
static void c1493(void) {
  int s = (int)2; one = 1;
  struct { unsigned p : 3; unsigned char f : 3; unsigned q : 2; } x = {1, (unsigned char)20, 1};
  { float r = (float)(x.f = s * 1); P(1493, 0, r) }
  P(1493, 0, x.f)
  P(1493, 0, x.p + x.q * 10)
}
static void c1494(void) {
  int s = (int)-100; one = 1;
  struct { unsigned p : 3; unsigned f : 7; unsigned q : 2; } x = {1, (unsigned)-1, 1};
  { unsigned r = (unsigned)((x.f)--); P(1494, 0, r) }
  P(1494, 0, x.f)
  P(1494, 0, x.p + x.q * 10)
}
static void c1495(void) {
  double s = (double)2; one = 1;
  long long y[3] = {(long long)1, (long long)1, (long long)1}, *x = y;
  { unsigned char r = (unsigned char)(x[idx(one)] += s); P(1495, 0, r) }
  P(1495, 0, x[1])
}
static void c1496(void) {
  unsigned short s = (unsigned short)0; one = 1;
  static unsigned long x; x = (unsigned long)1;
  { float r = (float)(x ^= s); P(1496, 0, r) }
  P(1496, 0, x)
}
static void c1497(void) {
  short s = (short)5; one = 1;
  struct { char c; unsigned short f; char e; } x = {1, (unsigned short)7, 2};
  { long long r = (long long)(x.f *= s * 1); P(1497, 0, r) }
  P(1497, 0, x.f)
  P(1497, 0, x.c + x.e)
  P(1497, 0, (x.f) + 1)
  P(1497, 0, sizeof(x.f))
}
static void c1498(void) {
  double s = (double)2; one = 1;
  long y = (long)5, *z = &y, **x = &z;
  { unsigned char r = (unsigned char)(**x /= s + one); P(1498, 0, r) }
  P(1498, 0, **x)
  P(1498, 0, (**x) + 1)
  P(1498, 0, sizeof(**x))
}
static void c1499(void) {
  _Bool s = (_Bool)3; one = 1;
  unsigned long y[4] = {(unsigned long)2147483647, (unsigned long)2147483647, (unsigned long)2147483647, 1}, *x = y;
  { float r = (float)(*x++ |= s * 1); P(1499, 0, r) }
  P(1499, 0, y[0])
  P(1499, 0, x - y)
  P(1499, 0, y[1])
  P(1499, 0, (y[0]) + 1)
  P(1499, 0, sizeof(y[0]))
}
int main(void) { c0(); c1(); c2(); c3(); c4(); c5(); c6(); c7(); c8(); c9(); c10(); c11(); c12(); c13(); c14(); c15(); c16(); c17(); c18(); c19(); c20(); c21(); c22(); c23(); c24(); c25(); c26(); c27(); c28(); c29(); c30(); c31(); c32(); c33(); c34(); c35(); c36(); c37(); c38(); c39(); c40(); c41(); c42(); c43(); c44(); c45(); c46(); c47(); c48(); c49(); c50(); c51(); c52(); c53(); c54(); c55(); c56(); c57(); c58(); c59(); c60(); c61(); c62(); c63(); c64(); c65(); c66(); c67(); c68(); c69(); c70(); c71(); c72(); c73(); c74(); c75(); c76(); c77(); c78(); c79(); c80(); c81(); c82(); c83(); c84(); c85(); c86(); c87(); c88(); c89(); c90(); c91(); c92(); c93(); c94(); c95(); c96(); c97(); c98(); c99(); c100(); c101(); c102(); c103(); c104(); c105(); c106(); c107(); c108(); c109(); c110(); c111(); c112(); c113(); c114(); c115(); c116(); c117(); c118(); c119(); c120(); c121(); c122(); c123(); c124(); c125(); c126(); c127(); c128(); c129(); c130(); c131(); c132(); c133(); c134(); c135(); c136(); c137(); c138(); c139(); c140(); c141(); c142(); c143(); c144(); c145(); c146(); c147(); c148(); c149(); c150(); c151(); c152(); c153(); c154(); c155(); c156(); c157(); c158(); c159(); c160(); c161(); c162(); c163(); c164(); c165(); c166(); c167(); c168(); c169(); c170(); c171(); c172(); c173(); c174(); c175(); c176(); c177(); c178(); c179(); c180(); c181(); c182(); c183(); c184(); c185(); c186(); c187(); c188(); c189(); c190(); c191(); c192(); c193(); c194(); c195(); c196(); c197(); c198(); c199(); c200(); c201(); c202(); c203(); c204(); c205(); c206(); c207(); c208(); c209(); c210(); c211(); c212(); c213(); c214(); c215(); c216(); c217(); c218(); c219(); c220(); c221(); c222(); c223(); c224(); c225(); c226(); c227(); c228(); c229(); c230(); c231(); c232(); c233(); c234(); c235(); c236(); c237(); c238(); c239(); c240(); c241(); c242(); c243(); c244(); c245(); c246(); c247(); c248(); c249(); c250(); c251(); c252(); c253(); c254(); c255(); c256(); c257(); c258(); c259(); c260(); c261(); c262(); c263(); c264(); c265(); c266(); c267(); c268(); c269(); c270(); c271(); c272(); c273(); c274(); c275(); c276(); c277(); c278(); c279(); c280(); c281(); c282(); c283(); c284(); c285(); c286(); c287(); c288(); c289(); c290(); c291(); c292(); c293(); c294(); c295(); c296(); c297(); c298(); c299(); c300(); c301(); c302(); c303(); c304(); c305(); c306(); c307(); c308(); c309(); c310(); c311(); c312(); c313(); c314(); c315(); c316(); c317(); c318(); c319(); c320(); c321(); c322(); c323(); c324(); c325(); c326(); c327(); c328(); c329(); c330(); c331(); c332(); c333(); c334(); c335(); c336(); c337(); c338(); c339(); c340(); c341(); c342(); c343(); c344(); c345(); c346(); c347(); c348(); c349(); c350(); c351(); c352(); c353(); c354(); c355(); c356(); c357(); c358(); c359(); c360(); c361(); c362(); c363(); c364(); c365(); c366(); c367(); c368(); c369(); c370(); c371(); c372(); c373(); c374(); c375(); c376(); c377(); c378(); c379(); c380(); c381(); c382(); c383(); c384(); c385(); c386(); c387(); c388(); c389(); c390(); c391(); c392(); c393(); c394(); c395(); c396(); c397(); c398(); c399(); c400(); c401(); c402(); c403(); c404(); c405(); c406(); c407(); c408(); c409(); c410(); c411(); c412(); c413(); c414(); c415(); c416(); c417(); c418(); c419(); c420(); c421(); c422(); c423(); c424(); c425(); c426(); c427(); c428(); c429(); c430(); c431(); c432(); c433(); c434(); c435(); c436(); c437(); c438(); c439(); c440(); c441(); c442(); c443(); c444(); c445(); c446(); c447(); c448(); c449(); c450(); c451(); c452(); c453(); c454(); c455(); c456(); c457(); c458(); c459(); c460(); c461(); c462(); c463(); c464(); c465(); c466(); c467(); c468(); c469(); c470(); c471(); c472(); c473(); c474(); c475(); c476(); c477(); c478(); c479(); c480(); c481(); c482(); c483(); c484(); c485(); c486(); c487(); c488(); c489(); c490(); c491(); c492(); c493(); c494(); c495(); c496(); c497(); c498(); c499(); c500(); c501(); c502(); c503(); c504(); c505(); c506(); c507(); c508(); c509(); c510(); c511(); c512(); c513(); c514(); c515(); c516(); c517(); c518(); c519(); c520(); c521(); c522(); c523(); c524(); c525(); c526(); c527(); c528(); c529(); c530(); c531(); c532(); c533(); c534(); c535(); c536(); c537(); c538(); c539(); c540(); c541(); c542(); c543(); c544(); c545(); c546(); c547(); c548(); c549(); c550(); c551(); c552(); c553(); c554(); c555(); c556(); c557(); c558(); c559(); c560(); c561(); c562(); c563(); c564(); c565(); c566(); c567(); c568(); c569(); c570(); c571(); c572(); c573(); c574(); c575(); c576(); c577(); c578(); c579(); c580(); c581(); c582(); c583(); c584(); c585(); c586(); c587(); c588(); c589(); c590(); c591(); c592(); c593(); c594(); c595(); c596(); c597(); c598(); c599(); c600(); c601(); c602(); c603(); c604(); c605(); c606(); c607(); c608(); c609(); c610(); c611(); c612(); c613(); c614(); c615(); c616(); c617(); c618(); c619(); c620(); c621(); c622(); c623(); c624(); c625(); c626(); c627(); c628(); c629(); c630(); c631(); c632(); c633(); c634(); c635(); c636(); c637(); c638(); c639(); c640(); c641(); c642(); c643(); c644(); c645(); c646(); c647(); c648(); c649(); c650(); c651(); c652(); c653(); c654(); c655(); c656(); c657(); c658(); c659(); c660(); c661(); c662(); c663(); c664(); c665(); c666(); c667(); c668(); c669(); c670(); c671(); c672(); c673(); c674(); c675(); c676(); c677(); c678(); c679(); c680(); c681(); c682(); c683(); c684(); c685(); c686(); c687(); c688(); c689(); c690(); c691(); c692(); c693(); c694(); c695(); c696(); c697(); c698(); c699(); c700(); c701(); c702(); c703(); c704(); c705(); c706(); c707(); c708(); c709(); c710(); c711(); c712(); c713(); c714(); c715(); c716(); c717(); c718(); c719(); c720(); c721(); c722(); c723(); c724(); c725(); c726(); c727(); c728(); c729(); c730(); c731(); c732(); c733(); c734(); c735(); c736(); c737(); c738(); c739(); c740(); c741(); c742(); c743(); c744(); c745(); c746(); c747(); c748(); c749(); c750(); c751(); c752(); c753(); c754(); c755(); c756(); c757(); c758(); c759(); c760(); c761(); c762(); c763(); c764(); c765(); c766(); c767(); c768(); c769(); c770(); c771(); c772(); c773(); c774(); c775(); c776(); c777(); c778(); c779(); c780(); c781(); c782(); c783(); c784(); c785(); c786(); c787(); c788(); c789(); c790(); c791(); c792(); c793(); c794(); c795(); c796(); c797(); c798(); c799(); c800(); c801(); c802(); c803(); c804(); c805(); c806(); c807(); c808(); c809(); c810(); c811(); c812(); c813(); c814(); c815(); c816(); c817(); c818(); c819(); c820(); c821(); c822(); c823(); c824(); c825(); c826(); c827(); c828(); c829(); c830(); c831(); c832(); c833(); c834(); c835(); c836(); c837(); c838(); c839(); c840(); c841(); c842(); c843(); c844(); c845(); c846(); c847(); c848(); c849(); c850(); c851(); c852(); c853(); c854(); c855(); c856(); c857(); c858(); c859(); c860(); c861(); c862(); c863(); c864(); c865(); c866(); c867(); c868(); c869(); c870(); c871(); c872(); c873(); c874(); c875(); c876(); c877(); c878(); c879(); c880(); c881(); c882(); c883(); c884(); c885(); c886(); c887(); c888(); c889(); c890(); c891(); c892(); c893(); c894(); c895(); c896(); c897(); c898(); c899(); c900(); c901(); c902(); c903(); c904(); c905(); c906(); c907(); c908(); c909(); c910(); c911(); c912(); c913(); c914(); c915(); c916(); c917(); c918(); c919(); c920(); c921(); c922(); c923(); c924(); c925(); c926(); c927(); c928(); c929(); c930(); c931(); c932(); c933(); c934(); c935(); c936(); c937(); c938(); c939(); c940(); c941(); c942(); c943(); c944(); c945(); c946(); c947(); c948(); c949(); c950(); c951(); c952(); c953(); c954(); c955(); c956(); c957(); c958(); c959(); c960(); c961(); c962(); c963(); c964(); c965(); c966(); c967(); c968(); c969(); c970(); c971(); c972(); c973(); c974(); c975(); c976(); c977(); c978(); c979(); c980(); c981(); c982(); c983(); c984(); c985(); c986(); c987(); c988(); c989(); c990(); c991(); c992(); c993(); c994(); c995(); c996(); c997(); c998(); c999(); c1000(); c1001(); c1002(); c1003(); c1004(); c1005(); c1006(); c1007(); c1008(); c1009(); c1010(); c1011(); c1012(); c1013(); c1014(); c1015(); c1016(); c1017(); c1018(); c1019(); c1020(); c1021(); c1022(); c1023(); c1024(); c1025(); c1026(); c1027(); c1028(); c1029(); c1030(); c1031(); c1032(); c1033(); c1034(); c1035(); c1036(); c1037(); c1038(); c1039(); c1040(); c1041(); c1042(); c1043(); c1044(); c1045(); c1046(); c1047(); c1048(); c1049(); c1050(); c1051(); c1052(); c1053(); c1054(); c1055(); c1056(); c1057(); c1058(); c1059(); c1060(); c1061(); c1062(); c1063(); c1064(); c1065(); c1066(); c1067(); c1068(); c1069(); c1070(); c1071(); c1072(); c1073(); c1074(); c1075(); c1076(); c1077(); c1078(); c1079(); c1080(); c1081(); c1082(); c1083(); c1084(); c1085(); c1086(); c1087(); c1088(); c1089(); c1090(); c1091(); c1092(); c1093(); c1094(); c1095(); c1096(); c1097(); c1098(); c1099(); c1100(); c1101(); c1102(); c1103(); c1104(); c1105(); c1106(); c1107(); c1108(); c1109(); c1110(); c1111(); c1112(); c1113(); c1114(); c1115(); c1116(); c1117(); c1118(); c1119(); c1120(); c1121(); c1122(); c1123(); c1124(); c1125(); c1126(); c1127(); c1128(); c1129(); c1130(); c1131(); c1132(); c1133(); c1134(); c1135(); c1136(); c1137(); c1138(); c1139(); c1140(); c1141(); c1142(); c1143(); c1144(); c1145(); c1146(); c1147(); c1148(); c1149(); c1150(); c1151(); c1152(); c1153(); c1154(); c1155(); c1156(); c1157(); c1158(); c1159(); c1160(); c1161(); c1162(); c1163(); c1164(); c1165(); c1166(); c1167(); c1168(); c1169(); c1170(); c1171(); c1172(); c1173(); c1174(); c1175(); c1176(); c1177(); c1178(); c1179(); c1180(); c1181(); c1182(); c1183(); c1184(); c1185(); c1186(); c1187(); c1188(); c1189(); c1190(); c1191(); c1192(); c1193(); c1194(); c1195(); c1196(); c1197(); c1198(); c1199(); c1200(); c1201(); c1202(); c1203(); c1204(); c1205(); c1206(); c1207(); c1208(); c1209(); c1210(); c1211(); c1212(); c1213(); c1214(); c1215(); c1216(); c1217(); c1218(); c1219(); c1220(); c1221(); c1222(); c1223(); c1224(); c1225(); c1226(); c1227(); c1228(); c1229(); c1230(); c1231(); c1232(); c1233(); c1234(); c1235(); c1236(); c1237(); c1238(); c1239(); c1240(); c1241(); c1242(); c1243(); c1244(); c1245(); c1246(); c1247(); c1248(); c1249(); c1250(); c1251(); c1252(); c1253(); c1254(); c1255(); c1256(); c1257(); c1258(); c1259(); c1260(); c1261(); c1262(); c1263(); c1264(); c1265(); c1266(); c1267(); c1268(); c1269(); c1270(); c1271(); c1272(); c1273(); c1274(); c1275(); c1276(); c1277(); c1278(); c1279(); c1280(); c1281(); c1282(); c1283(); c1284(); c1285(); c1286(); c1287(); c1288(); c1289(); c1290(); c1291(); c1292(); c1293(); c1294(); c1295(); c1296(); c1297(); c1298(); c1299(); c1300(); c1301(); c1302(); c1303(); c1304(); c1305(); c1306(); c1307(); c1308(); c1309(); c1310(); c1311(); c1312(); c1313(); c1314(); c1315(); c1316(); c1317(); c1318(); c1319(); c1320(); c1321(); c1322(); c1323(); c1324(); c1325(); c1326(); c1327(); c1328(); c1329(); c1330(); c1331(); c1332(); c1333(); c1334(); c1335(); c1336(); c1337(); c1338(); c1339(); c1340(); c1341(); c1342(); c1343(); c1344(); c1345(); c1346(); c1347(); c1348(); c1349(); c1350(); c1351(); c1352(); c1353(); c1354(); c1355(); c1356(); c1357(); c1358(); c1359(); c1360(); c1361(); c1362(); c1363(); c1364(); c1365(); c1366(); c1367(); c1368(); c1369(); c1370(); c1371(); c1372(); c1373(); c1374(); c1375(); c1376(); c1377(); c1378(); c1379(); c1380(); c1381(); c1382(); c1383(); c1384(); c1385(); c1386(); c1387(); c1388(); c1389(); c1390(); c1391(); c1392(); c1393(); c1394(); c1395(); c1396(); c1397(); c1398(); c1399(); c1400(); c1401(); c1402(); c1403(); c1404(); c1405(); c1406(); c1407(); c1408(); c1409(); c1410(); c1411(); c1412(); c1413(); c1414(); c1415(); c1416(); c1417(); c1418(); c1419(); c1420(); c1421(); c1422(); c1423(); c1424(); c1425(); c1426(); c1427(); c1428(); c1429(); c1430(); c1431(); c1432(); c1433(); c1434(); c1435(); c1436(); c1437(); c1438(); c1439(); c1440(); c1441(); c1442(); c1443(); c1444(); c1445(); c1446(); c1447(); c1448(); c1449(); c1450(); c1451(); c1452(); c1453(); c1454(); c1455(); c1456(); c1457(); c1458(); c1459(); c1460(); c1461(); c1462(); c1463(); c1464(); c1465(); c1466(); c1467(); c1468(); c1469(); c1470(); c1471(); c1472(); c1473(); c1474(); c1475(); c1476(); c1477(); c1478(); c1479(); c1480(); c1481(); c1482(); c1483(); c1484(); c1485(); c1486(); c1487(); c1488(); c1489(); c1490(); c1491(); c1492(); c1493(); c1494(); c1495(); c1496(); c1497(); c1498(); c1499(); return 0; }
