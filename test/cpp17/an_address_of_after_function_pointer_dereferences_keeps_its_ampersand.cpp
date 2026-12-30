// `&t1` compiled as `t1`: a `*f` had marked its syntax-tree node, and the number
// of that node was used again for the `t1`. A generated file, kept whole: any
// change to its code moves the numbers and hides the fault, so main prints
// nothing and the test is that the file compiles.
// bug-c-an-address-of-can-lose-its-ampersand
#pragma GCC diagnostic ignored "-Wnarrowing"
#include <stdio.h>
#define N __attribute__((noinline)) static
static int sink;
N double lim(double x) { return x > 1e5 || x < -1e5 ? 1.5 : (int)(x * 8) / 8.0; }
struct S1_0 { unsigned long long m0; int m1; };
struct S2_0 { struct S1_0 m0; };
N struct S2_0 f3_0(double p0, struct S2_0 p1) {
  unsigned char l0 = (((p0 <= p0) & 0xffff) ^ (((p1.m0.m0 & 0xffff) + (-32 & 0x3ff)) & 0x3ff));
  unsigned char l1 = (p1.m0.m1 ? ((p1.m0.m0 & 0xffff) - (p1.m0.m1 & 0x3ff)) : ((p1.m0.m1 & 0xff) >> 6));
  unsigned short l2 = ((((l0 & 0xffff) - (l1 & 0x3ff)) & 0xffff) | ((short)l0 & 0x3ff));
  p1 = p1;
  p1.m0.m1 |= ((unsigned long long)p1.m0.m0 < (short)256);
  p1 = p1;
  l2 = (lim(p0 * 6.0) <= p0);
  return p1;
}
N short f4_0(double p0, float p1, unsigned short p2, unsigned char p3, struct S2_0 p4) {
  double l0 = 7.0;
  struct S1_0 l1 = (struct S1_0){.m0 = (lim(p1 + l0) >= lim(p0 + p1)), .m1 = (p1 <= p1)};
  struct S1_0 *q1 = &l1;
  *q1 = l1;
  p4 = p4;
  p3 = (l1.m0 != (p1 == p1));
  if ((((p4.m0.m0 & 0xffff) | (p4.m0.m1 & 0x3ff)) >= ((l1.m0 & 0xffff) + (l1.m1 & 0x3ff)))) {
    p3 &= ((unsigned char)p3 ? (p1 >= p0) : p4.m0.m0); } else {
    p3 = l1.m0; }
  for (int i4 = 0; i4 < 4; i4++) {
    p0 = lim(p0 + ((1.250 > l0) ? l0 : -1.500));
    q1->m1 = (((p4.m0.m0 < p3) & 0xffff) * (((q1->m0 & 0xffff) - (245 & 0x3ff)) & 0x3ff)); }
  return ((l1.m0 == p2) == (-5.875f <= l0));
}
N signed char f5_0(int p0, unsigned p1, unsigned p2) {
  double l0 = lim(lim(8.0 - -3.875f) + lim(5.0 + 4.0));
  float l1 = l0;
  if (((float)l1 == (- l1))) {
    p0 ^= p1; } else {
    p1 ^= (long long)((p2 & 0xffff) - (-118 & 0x3ff)); }
  l0 = lim(l0 - 6.0);
  return (((-205 & 0xffff) - (-84 & 0x3ff)) ? ((p1 & 0xffff) - (-241 & 0x3ff)) : ((p1 & 0xffff) ^ (p2 & 0x3ff)));
}
static struct S2_0 (*t_f3_0)(double, struct S2_0) = f3_0;
static short (*t_f4_0)(double, float, unsigned short, unsigned char, struct S2_0) = f4_0;
static signed char (*t_f5_0)(int, unsigned, unsigned) = f5_0;
static void run_0(void) {
  printf("@0\n");
  { struct S2_0 x = f3_0((float)((8.0 == 0.0) & 0x3fff), (struct S2_0){.m0 = (struct S1_0){.m0 = (-3 == -3), .m1 = ((257 & 0xffff) ^ ((177 ? -3 : -3) & 0x3ff))}}); printf("%lld %lld\n", (long long)x.m0.m0, (long long)x.m0.m1); }
  { struct S2_0 x = f3_0((float)((int)4 & 0x3fff), (struct S2_0){.m0 = (struct S1_0){.m0 = (((4 & 0xffff) | (-13 & 0x3ff)) ? ((-36 & 0xffff) + (-296 & 0x3ff)) : 4), .m1 = (((4 ? 4 : 4) & 0xffff) * (((4 & 0xff) / 5) & 0x3ff))}}); printf("%lld %lld\n", (long long)x.m0.m0, (long long)x.m0.m1); }
  { struct S2_0 x = (*t_f3_0)(lim(3.0 * (float)(11 & 0x3fff)), (struct S2_0){.m0 = (struct S1_0){.m0 = 21, .m1 = (((int)3.0 & 0xffff) ^ (-295 & 0x3ff))}}); printf("%lld %lld\n", (long long)x.m0.m0, (long long)x.m0.m1); }
  printf("%lld\n", (long long)f4_0((double)lim(4.0 * 0.0), (double)((3.0 > 0.0) & 0x3fff), -3, 157, (struct S2_0){.m0 = (struct S1_0){.m0 = -3, .m1 = (long long)((-71 & 0xffff) - (-3 & 0x3ff))}}));
  printf("%lld\n", (long long)f4_0((float)(((-276 & 0xffff) ^ (4 & 0x3ff)) & 0x3fff), (- (- 1.5)), 4, (int)lim(2.250 * 6.0), (struct S2_0){.m0 = (struct S1_0){.m0 = (((4 != 4) & 0xffff) - (((4 & 0xffff) | (4 & 0x3ff)) & 0x3ff)), .m1 = (int)(4 ? 1.5 : 8.750f)}}));
  printf("%lld\n", (long long)(*t_f4_0)(7.0, 3.0, ((11 & 0xffff) * ((signed char)249 & 0x3ff)), (int)3.0, (struct S2_0){.m0 = (struct S1_0){.m0 = (3.0 < 3.0), .m1 = (unsigned char)100}}));
  printf("%lld\n", (long long)f5_0(((-3 & 0xffff) | (((-3 & 0xffff) - (-3 & 0x3ff)) & 0x3ff)), -3, (int)lim(0.0 * -9.375)));
  printf("%lld\n", (long long)f5_0(((((4 & 0xffff) ^ (4 & 0x3ff)) & 0xffff) - ((short)4 & 0x3ff)), 4, (((4 ? 4 : 191) & 0xffff) | (4 & 0x3ff))));
  printf("%lld\n", (long long)(*t_f5_0)((int)(-194 ? 11 : 137), (11 ? (11 == 11) : 11), (int)lim(1.750 + 3.0)));
}

struct S1_1 { unsigned m0; int m1:11; int m2; };
struct S2_1 { signed char m0; unsigned char m1[4]; unsigned m2; };
struct S3_1 { signed char m0; int m1:2; unsigned short m2; short m3; };
N double f4_1(double p0) {
  float l0 = p0;
  struct S2_1 l1 = (struct S2_1){.m0 = 228, .m1 = {(((int)l0 & 0xffff) + ((p0 < p0) & 0x3ff)), (unsigned long long)(7.0 < p0), (short)((-14 & 0xffff) + (-210 & 0x3ff)), (signed char)((159 & 0xff) >> 1)}, .m2 = ((((149 & 0xffff) * (-3 & 0x3ff)) & 0xff) / 6)};
  struct S2_1 *q1 = &l1;
  float l2 = (float)((int)3.0 & 0x3fff);
  q1->m1[0] = l1.m1[2];
  return (double)(((245 & 0xff) % 4) & 0x3fff);
}
N unsigned long long f5_1(void) {
  unsigned l0 = (lim(3.0 - 5.0) == 0.0);
  l0 = (((int)5.625f & 0xffff) - ((int)-6.625 & 0x3ff));
  l0 = (lim(1.0 * 8.0) < lim(5.0 - -4.250));
  for (int i2 = 0; i2 < 3; i2++) {
    l0 = (((int)5.0 & 0xffff) | (((171 & 0xffff) + (l0 & 0x3ff)) & 0x3ff));
    l0 = (lim(8.250 + 2.0) > -4.000); }
  l0 = ((double)-9.625f != 5.750f);
  return (lim(2.0 * 1.625) != (float)(l0 & 0x3fff));
}
static double (*t_f4_1)(double) = f4_1;
static unsigned long long (*t_f5_1)(void) = f5_1;
static void run_1(void) {
  printf("@1\n");
  printf("%g\n", f4_1((53 ? 0.0 : (- 0.0))));
  printf("%g\n", f4_1(lim(lim(1.5 - 2.0) * lim(1.5 - 1.5))));
  printf("%g\n", (*t_f4_1)(lim(lim(3.0 - 3.0) + (11 ? 3.0 : 3.0))));
  printf("%lld\n", (long long)f5_1());
  printf("%lld\n", (long long)f5_1());
  printf("%lld\n", (long long)(*t_f5_1)());
}

struct S1_2 { long long m0; unsigned long long m1; float m2; unsigned short m3; };
struct S2_2 { double m0; double m1; unsigned char m2; };
struct S3_2 { int m0[1]; unsigned short m1; signed char m2; float m3; signed char m4; };
N struct S2_2 f4_2(double p0, signed char p1, int p2, struct S3_2 p3, signed char p4, struct S3_2 p5, short p6, double p7) {
  unsigned char l0 = (int)(double)(p2 & 0x3fff);
  short l1 = p3.m4;
  signed char l2 = p3.m4;
  p5 = p3;
  return (struct S2_2){.m0 = p5.m3, .m1 = (double)((p3.m4 != p1) & 0x3fff), .m2 = -228};
}
N float f5_2(float p0, float p1, double p2) {
  double l0 = lim(p1 * (110 ? p1 : p1));
  struct S2_2 l1 = f4_2((float)((-284 ? 116 : 100) & 0x3fff), ((75 & 0xffff) + (-44 & 0x3ff)), -250, (struct S3_2){.m0 = {(int)lim(p1 + 4.0)}, .m1 = ((((-63 & 0xff) / 7) & 0xffff) + (((-49 & 0xff) % 7) & 0x3ff)), .m2 = (int)lim(p2 - p0), .m3 = 0.375, .m4 = (short)((-297 & 0xffff) | (6 & 0x3ff))}, 78, (struct S3_2){.m0 = {(((86 & 0xffff) + (-291 & 0x3ff)) >= ((-158 & 0xffff) - (-29 & 0x3ff)))}, .m1 = -82, .m2 = (unsigned)((-238 & 0xffff) + (-173 & 0x3ff)), .m3 = (float)(((-132 & 0xffff) * (-161 & 0x3ff)) & 0x3fff), .m4 = ((147 & 0xff) << 4)}, ((-190 & 0xffff) ^ (((70 & 0xffff) + (-74 & 0x3ff)) & 0x3ff)), (float)(((265 & 0xffff) * (63 & 0x3ff)) & 0x3fff));
  l1.m1 = 2.250;
  l1.m1 = lim(l1.m1 + lim((float)-7.125 * lim(l1.m1 * p1)));
  return p1;
}
N float f6_2(double p0) {
  unsigned long long l0 = (((-14 ? 297 : 125) & 0xffff) | ((p0 != p0) & 0x3ff));
  struct S2_2 l1 = f4_2(5.0, ((((-134 & 0xffff) + (103 & 0x3ff)) & 0xffff) ^ (((l0 & 0xffff) * (l0 & 0x3ff)) & 0x3ff)), (int)(double)(l0 & 0x3fff), (struct S3_2){.m0 = {(((l0 & 0xffff) - (164 & 0x3ff)) ? (unsigned char)291 : -156)}, .m1 = l0, .m2 = (unsigned short)(unsigned char)l0, .m3 = p0, .m4 = ((4.0 <= p0) < l0)}, 173, (struct S3_2){.m0 = {l0}, .m1 = 222, .m2 = l0, .m3 = ((int)p0 ? (float)(l0 & 0x3fff) : (double)p0), .m4 = ((((243 & 0xffff) * (l0 & 0x3ff)) & 0xffff) | (((l0 & 0xffff) | (36 & 0x3ff)) & 0x3ff))}, (((l0 & 0xffff) ^ (94 & 0x3ff)) != ((l0 & 0xff) >> 6)), p0);
  struct S2_2 *q1 = &l1;
  struct S1_2 l2 = (struct S1_2){.m0 = (int)(l1.m2 ? -3.875 : l1.m0), .m1 = ((((q1->m2 & 0xffff) + (l0 & 0x3ff)) & 0xff) % 1), .m2 = q1->m0, .m3 = ((((l0 & 0xffff) * (262 & 0x3ff)) & 0xffff) | ((q1->m2 ? q1->m2 : l0) & 0x3ff))};
  struct S1_2 *q2 = &l2;
  l2.m3 |= 266;
  return (((l2.m1 & 0xffff) * (q2->m0 & 0x3ff)) ? lim(l2.m2 * q2->m2) : lim(p0 + 2.0));
}
N short f7_2(unsigned long long p0, struct S3_2 p1, unsigned char p2, float p3) {
  int l0 = (p1.m2 >= (unsigned)p1.m2);
  p1 = (struct S3_2){.m0 = {((p1.m0[0] >= l0) ? p1.m0[0] : (p1.m2 ? p1.m0[0] : p0))}, .m1 = (int)(float)p3, .m2 = (int)(-274 ? p1.m3 : p3), .m3 = lim(p1.m3 + lim(4.0 + p3)), .m4 = 31};
  return (((p1.m3 == p1.m3) & 0xffff) + ((long long)p1.m1 & 0x3ff));
}
N struct S2_2 f8_2(unsigned long long p0, struct S2_2 p1, struct S1_2 p2, float p3, unsigned short p4, float p5, unsigned long long p6) {
  unsigned long long l0 = (((p2.m0 ? p2.m0 : p2.m1) & 0xffff) + (((p1.m2 & 0xffff) + (p2.m3 & 0x3ff)) & 0x3ff));
  struct S2_2 l1 = p1;
  struct S2_2 *q1 = &l1;
  p6 ^= ((q1->m2 & 0xffff) - (((l1.m2 & 0xffff) + (q1->m2 & 0x3ff)) & 0x3ff));
  p3 = lim(p3 - (float)(p2.m3 ? p5 : p1.m1));
  return *q1;
}
static struct S2_2 (*t_f4_2)(double, signed char, int, struct S3_2, signed char, struct S3_2, short, double) = f4_2;
static float (*t_f5_2)(float, float, double) = f5_2;
static float (*t_f6_2)(double) = f6_2;
static short (*t_f7_2)(unsigned long long, struct S3_2, unsigned char, float) = f7_2;
static struct S2_2 (*t_f8_2)(unsigned long long, struct S2_2, struct S1_2, float, unsigned short, float, unsigned long long) = f8_2;
static void run_2(void) {
  printf("@2\n");
  { struct S2_2 x = f4_2(0.0, ((-3 & 0xff) >> 1), (unsigned)(-3 ? -3 : -3), (struct S3_2){.m0 = {(((int)0.0 & 0xffff) ^ ((6.0 < 4.0) & 0x3ff))}, .m1 = (((0.0 == -6.750f) & 0xffff) ^ ((-3 ? 133 : -3) & 0x3ff)), .m2 = (lim(0.0 * -4.750) < lim(6.0 * -4.000)), .m3 = lim(lim(0.0 - 0.0) + 0.0), .m4 = -3}, 257, (struct S3_2){.m0 = {-3}, .m1 = 169, .m2 = ((-3 ? -3 : -3) < (-3 ? -3 : -3)), .m3 = lim((-3 ? -0.625 : 0.0) * lim(0.0 - 0.0)), .m4 = ((((-3 & 0xffff) * (-47 & 0x3ff)) & 0xffff) - (((-3 & 0xffff) + (-3 & 0x3ff)) & 0x3ff))}, ((((-3 & 0xffff) | (-3 & 0x3ff)) & 0xffff) + ((0.0 == 0.0) & 0x3ff)), lim(0.0 * 7.0)); printf("%g %g %lld\n", x.m0, x.m1, (long long)x.m2); }
  { struct S2_2 x = f4_2(lim(lim(4.0 * 1.5) - 1.5), ((4 & 0xffff) * (163 & 0x3ff)), ((4 & 0xffff) - (4 & 0x3ff)), (struct S3_2){.m0 = {(lim(1.5 - -7.625) >= (double)1.5)}, .m1 = (((unsigned)214 & 0xff) << 4), .m2 = (signed char)((-1 & 0xffff) * (-176 & 0x3ff)), .m3 = 8.0, .m4 = (((4 & 0xffff) - (276 & 0x3ff)) >= (1.5 == 1.0))}, (1.5 < lim(1.5 + 1.5)), (struct S3_2){.m0 = {(int)lim(1.5 + -1.375f)}, .m1 = (((-285 & 0xffff) + (4 & 0x3ff)) ? (1.5 == 9.500) : (unsigned)109), .m2 = 4, .m3 = lim(1.5 + lim(1.5 - 1.5)), .m4 = 4}, ((4 & 0xff) / 2), lim(1.5 + 6.0)); printf("%g %g %lld\n", x.m0, x.m1, (long long)x.m2); }
  { struct S2_2 x = (*t_f4_2)((double)(-170 ? 3.0 : 3.0), (short)((11 & 0xffff) ^ (11 & 0x3ff)), ((((11 & 0xffff) | (218 & 0x3ff)) & 0xff) % 7), (struct S3_2){.m0 = {(int)(11 >= 11)}, .m1 = ((11 & 0xff) >> 2), .m2 = 11, .m3 = 3.0, .m4 = 11}, (int)(double)(11 & 0x3fff), (struct S3_2){.m0 = {((-52 & 0xffff) - ((11 < 11) & 0x3ff))}, .m1 = (short)((11 & 0xffff) * (11 & 0x3ff)), .m2 = (((3.0 == 3.0) & 0xffff) * ((11 < 11) & 0x3ff)), .m3 = (11 ? lim(3.0 * 5.0) : (double)-1.750), .m4 = 11}, (unsigned char)(3.0 != 3.0), (float)(11 & 0x3fff)); printf("%g %g %lld\n", x.m0, x.m1, (long long)x.m2); }
  printf("%g\n", f5_2(lim(0.0 + lim(0.0 * 0.0)), (float)(-3 ? 0.0 : 0.0), 0.0));
  printf("%g\n", f5_2((- lim(1.5 - 1.5)), 2.0, 1.5));
  printf("%g\n", (*t_f5_2)(3.0, (((11 & 0xff) << 2) ? lim(9.250f + 3.0) : (float)(11 & 0x3fff)), lim(lim(3.0 + 3.0) - (float)(11 & 0x3fff))));
  printf("%g\n", f6_2((-3 ? lim(0.0 + 0.0) : (- 5.0))));
  printf("%g\n", f6_2(4.0));
  printf("%g\n", (*t_f6_2)(3.0));
  printf("%lld\n", (long long)f7_2(((int)0.0 ? ((-62 & 0xffff) - (-3 & 0x3ff)) : (int)0.0), (struct S3_2){.m0 = {(unsigned short)(int)0.0}, .m1 = (unsigned)((-3 & 0xff) % 6), .m2 = (((unsigned)-3 & 0xffff) - (-3 & 0x3ff)), .m3 = 0.0, .m4 = (int)(float)(-283 & 0x3fff)}, (int)(0.0 <= 2.0), 0.0));
}

struct S1_3 { int m0:11; signed char m1; double m2[2]; float m3; };
struct S2_3 { unsigned long long m0; long long m1[1]; unsigned short m2; };
N unsigned f3_3(unsigned short p0, struct S1_3 p1, float p2, long long p3, signed char p4, float p5) {
  unsigned l0 = (((signed char)p3 & 0xffff) * ((int)p1.m2[0] & 0x3ff));
  p2 = lim(p2 + (((p3 & 0xff) / 4) ? (double)(l0 & 0x3fff) : lim(p5 * -3.750)));
  return -65;
}
N float f4_3(unsigned long long p0, struct S2_3 p1) {
  float l0 = ((int)6.0 ? -1.625 : (float)(-83 & 0x3fff));
  signed char l1 = ((p1.m2 & 0xffff) - ((p1.m1[0] ? p0 : p1.m0) & 0x3ff));
  l1 &= p1.m0;
  p1.m0 ^= (unsigned char)(signed char)p1.m0;
  l1 = (signed char)(p1.m0 ? p1.m2 : p1.m2);
  l1 |= (((unsigned short)-162 & 0xff) / 7);
  return l0;
}
N unsigned long long f5_3(signed char p0, struct S2_3 p1, double p2, unsigned char p3, struct S1_3 p4) {
  int l0 = p3;
  return (((int)p2 & 0xffff) ^ (((p4.m0 & 0xff) << 3) & 0x3ff));
}
N long long f6_3(struct S1_3 p0, struct S1_3 p1, struct S2_3 p2, float p3) {
  unsigned char l0 = (int)(double)(p1.m1 & 0x3fff);
  int l1 = (unsigned char)(p1.m2[0] != p0.m2[1]);
  p3 = f4_3(p2.m1[0], p2);
  p1.m3 = lim(p1.m3 * lim(lim(p1.m3 + p1.m3) + p1.m3));
  return ((p2.m1[0] & 0xffff) ^ (l0 & 0x3ff));
}
N double f7_3(float p0, unsigned long long p1) {
  unsigned short l0 = (long long)((p1 & 0xffff) ^ (p1 & 0x3ff));
  unsigned l1 = (((p1 & 0xffff) + (l0 & 0x3ff)) ? (unsigned char)-14 : ((p1 & 0xffff) | (l0 & 0x3ff)));
  struct S2_3 l2 = (struct S2_3){.m0 = (p0 == p0), .m1 = {l0}, .m2 = ((float)(-293 & 0x3fff) < (- 0.250f))};
  l2.m2 ^= ((l2.m0 & 0xffff) ^ (((214 & 0xffff) * (141 & 0x3ff)) & 0x3ff));
  if ((unsigned short)l0) {
    l1 = p1; } else {
    l2 = l2; }
  l0 = l2.m1[0];
  l1 = f3_3((p0 <= (double)(-41 & 0x3fff)), (struct S1_3){.m0 = ((-139 & 0xff) / 7), .m1 = (p0 != (double)(l2.m2 & 0x3fff)), .m2 = {-2.500}, .m3 = p0}, p0, (l2.m2 ? (p0 <= p0) : ((p1 & 0xffff) | (l2.m0 & 0x3ff))), (((4.0 < 4.0) & 0xffff) | ((unsigned char)l2.m2 & 0x3ff)), ((unsigned short)l2.m0 ? p0 : lim(p0 + p0)));
  p0 = lim(lim(p0 * p0) + (float)(l2.m0 & 0x3fff));
  return lim(p0 * p0);
}
static unsigned (*t_f3_3)(unsigned short, struct S1_3, float, long long, signed char, float) = f3_3;
static float (*t_f4_3)(unsigned long long, struct S2_3) = f4_3;
static unsigned long long (*t_f5_3)(signed char, struct S2_3, double, unsigned char, struct S1_3) = f5_3;
static long long (*t_f6_3)(struct S1_3, struct S1_3, struct S2_3, float) = f6_3;
static double (*t_f7_3)(float, unsigned long long) = f7_3;
static void run_3(void) {
  printf("@3\n");
  printf("%lld\n", (long long)f3_3((unsigned char)((-3 & 0xffff) * (-3 & 0x3ff)), (struct S1_3){.m0 = ((((294 & 0xffff) - (-3 & 0x3ff)) & 0xffff) + ((signed char)-3 & 0x3ff)), .m1 = -3, .m2 = {0.0}, .m3 = (double)0.0}, lim(lim(0.0 * 0.0) * lim(4.0 + 0.0)), ((unsigned long long)-3 ? -3 : ((-3 & 0xffff) + (-3 & 0x3ff))), (-175 ? (int)0.0 : (-3 >= -3)), (((-3 & 0xff) >> 1) ? (- 0.0) : lim(0.0 - 5.0))));
  printf("%lld\n", (long long)(*t_f6_3)((struct S1_3){.m0 = (int)lim(3.0 + 3.0), .m1 = ((((192 & 0xff) << 1) & 0xffff) | (((11 & 0xffff) + (18 & 0x3ff)) & 0x3ff)), .m2 = {lim(3.0 * 3.0)}, .m3 = lim(3.0 + 3.0)}, (struct S1_3){.m0 = (((int)3.0 & 0xffff) | (((11 & 0xffff) + (42 & 0x3ff)) & 0x3ff)), .m1 = ((11 & 0xffff) + ((int)3.0 & 0x3ff)), .m2 = {3.0, lim(lim(3.0 * 3.0) * lim(3.0 - 3.0))}, .m3 = (- -1.000f)}, (struct S2_3){.m0 = ((-155 & 0xff) << 3), .m1 = {(((3.0 != 3.0) & 0xffff) - ((3.0 <= 6.0) & 0x3ff))}, .m2 = ((11 ? 8.0 : 3.0) >= lim(3.0 * 3.0))}, lim((11 ? 3.0 : 3.0) - 3.0)));
  printf("%g\n", f7_3(-8.000, (((-3 < -251) & 0xffff) + ((17 ? -169 : -3) & 0x3ff))));
  printf("%g\n", f7_3(lim((- 1.5) - lim(1.5 * 1.5)), (signed char)(1.5 <= 1.5)));
  printf("%g\n", (*t_f7_3)(((3.0 == 3.0) ? 3.0 : (11 ? 3.0 : 3.0)), (int)2.0));
}

struct S1_4 { unsigned m0:6; int m1:14; };
struct S2_4 { int m0; unsigned long long m1; unsigned long long m2; };
N short f3_4(struct S2_4 p0) {
  float l0 = -2.000f;
  if ((-36 < ((p0.m2 & 0xffff) - (150 & 0x3ff)))) {
    p0.m0 = ((((p0.m1 & 0xffff) ^ (p0.m1 & 0x3ff)) & 0xff) >> 5); } else {
    p0.m2 ^= (int)l0; }
  return (((p0.m0 & 0xffff) | (-18 & 0x3ff)) ? (unsigned long long)p0.m1 : (unsigned short)p0.m1);
}
N float f4_4(double p0, unsigned char p1, struct S2_4 p2) {
  float l0 = lim(3.0 * lim(p0 + p0));
  signed char l1 = (unsigned long long)-119;
  long long l2 = (((p1 & 0xff) << 8) ? p2.m1 : ((p2.m1 & 0xffff) + (p2.m0 & 0x3ff)));
  p2.m0 = (p2.m2 ? (l0 > p0) : (int)9.625f);
  p2.m0 |= (((p2.m1 & 0xffff) - (l1 & 0x3ff)) ? (int)p0 : (l2 ? l2 : p2.m2));
  p2.m1 |= ((((-242 & 0xffff) * (-258 & 0x3ff)) & 0xffff) - (((l2 & 0xff) % 3) & 0x3ff));
  return ((p2.m2 ? p2.m0 : p2.m1) ? (float)p0 : (double)(l1 & 0x3fff));
}
N struct S2_4 f5_4(int p0, double p1, float p2, struct S1_4 p3, long long p4, unsigned char p5, unsigned char p6) {
  p3.m0 = (p5 != p6);
  return (struct S2_4){.m0 = ((((p3.m0 & 0xffff) + (p5 & 0x3ff)) & 0xffff) | ((p5 < p3.m1) & 0x3ff)), .m1 = (((p5 & 0xffff) * (p3.m0 & 0x3ff)) ? (short)p3.m1 : p3.m1), .m2 = ((((p5 & 0xffff) | (p5 & 0x3ff)) & 0xffff) * (p6 & 0x3ff))};
}
static short (*t_f3_4)(struct S2_4) = f3_4;
static float (*t_f4_4)(double, unsigned char, struct S2_4) = f4_4;
static struct S2_4 (*t_f5_4)(int, double, float, struct S1_4, long long, unsigned char, unsigned char) = f5_4;
static void run_4(void) {
  printf("@4\n");
  printf("%lld\n", (long long)f3_4((struct S2_4){.m0 = ((int)-3 ? -3 : ((-3 & 0xffff) ^ (-3 & 0x3ff))), .m1 = 258, .m2 = (lim(3.0 * 0.0) <= 0.0)}));
  printf("%lld\n", (long long)f3_4((struct S2_4){.m0 = ((((-262 & 0xffff) ^ (4 & 0x3ff)) & 0xffff) ^ (((4 & 0xff) % 5) & 0x3ff)), .m1 = (long long)((4 & 0xffff) ^ (47 & 0x3ff)), .m2 = ((((4 & 0xffff) * (4 & 0x3ff)) & 0xffff) - ((int)4 & 0x3ff))}));
  { struct S2_4 x = f5_4((int)lim(3.0 + 1.5), lim(1.5 - (double)(-196 & 0x3fff)), lim(lim(-9.125f - 5.0) * 1.5), (struct S1_4){.m0 = (unsigned short)(185 < -129), .m1 = (((68 >= 4) & 0xff) >> 5)}, (((-72 ? 4 : 4) & 0xffff) + ((int)1.5 & 0x3ff)), 4, (((178 != 4) & 0xffff) - (((81 & 0xffff) | (-174 & 0x3ff)) & 0x3ff))); printf("%lld %lld %lld\n", (long long)x.m0, (long long)x.m1, (long long)x.m2); }
  { struct S2_4 x = (*t_f5_4)(11, lim((235 ? 0.0 : 3.0) * (double)3.0), 3.0, (struct S1_4){.m0 = 11, .m1 = ((((11 & 0xffff) * (11 & 0x3ff)) & 0xff) / 7)}, (unsigned short)11, (int)lim(3.0 - 5.0), ((161 ? 11 : -126) ? (unsigned)-27 : ((11 & 0xffff) | (11 & 0x3ff)))); printf("%lld %lld %lld\n", (long long)x.m0, (long long)x.m1, (long long)x.m2); }
}

struct S1_5 { double m0; unsigned char m1[4]; int m2[4]; unsigned short m3[2]; int m4:14; };
struct S2_5 { struct S1_5 m0; };
struct S3_5 { int m0; unsigned m1:8; };
N struct S3_5 f4_5(float p0) {
  float l0 = (((225 & 0xffff) | (-228 & 0x3ff)) ? lim(p0 * 7.750f) : (float)(9 & 0x3fff));
  double l1 = l0;
  unsigned l2 = -183;
  if (-86) {
    l0 = p0; } else {
    l0 = lim(l0 - lim(lim(l0 + l1) - lim(l1 - p0))); }
  l1 = lim(l1 - (- -3.000f));
}
N unsigned char f5_5(signed char p0, float p1, struct S3_5 p2, double p3, int p4, struct S1_5 p5) {
  unsigned l0 = (int)lim(p5.m0 - p5.m0);
  float l1 = p5.m0;
  unsigned long long l2 = ((p3 < l1) != p5.m1[2]);
  p0 |= ((((p5.m1[1] & 0xffff) | (-38 & 0x3ff)) & 0xffff) ^ (((p2.m1 & 0xff) / 6) & 0x3ff));
  p5 = p5;
  p3 = (float)(p5.m1[2] & 0x3fff);
  return (int)(-88 == p5.m2[2]);
}
static struct S3_5 (*t_f4_5)(float) = f4_5;
static unsigned char (*t_f5_5)(signed char, float, struct S3_5, double, int, struct S1_5) = f5_5;
static void run_5(void) {
  printf("@5\n");
  { struct S3_5 x = f4_5(lim(lim(0.0 * 0.0) - (-3 ? 0.0 : 0.0))); printf("%lld %lld\n", (long long)x.m0, (long long)x.m1); }
}

struct S1_6 { signed char m0; double m1; };
N double f2_6(float p0, signed char p1, double p2, double p3) {
  int l0 = (((unsigned long long)p1 & 0xff) >> 8);
  for (int i0 = 0; i0 < 4; i0++) {
    p1 &= ((p1 & 0xffff) * (l0 & 0x3ff));
    p2 = lim(p2 - lim(lim(p3 + p3) - (l0 ? p2 : p0))); }
  return (((p1 & 0xffff) | (l0 & 0x3ff)) ? lim(p3 - p3) : (- p2));
}
N struct S1_6 f3_6(int p0) {
  unsigned short l0 = ((80 & 0xffff) ^ (((p0 & 0xffff) | (-130 & 0x3ff)) & 0x3ff));
  unsigned char l1 = ((((p0 & 0xffff) | (l0 & 0x3ff)) & 0xff) % 2);
  short l2 = (-9.250 != 3.0);
  l0 |= (((unsigned long long)l2 & 0xffff) - (((l0 & 0xff) >> 1) & 0x3ff));
  l2 ^= ((- 8.0) >= 0.0);
  return (struct S1_6){.m0 = ((l0 >= p0) == l1), .m1 = (((-11 & 0xffff) * (l1 & 0x3ff)) ? -5.375f : 9.500)};
}
N unsigned char f4_6(unsigned short p0, signed char p1, unsigned long long p2) {
  signed char l0 = (((-120 == -59) & 0xffff) + (((p1 & 0xff) % 3) & 0x3ff));
  return ((((29 & 0xffff) ^ (-273 & 0x3ff)) & 0xffff) * ((p1 ? p1 : l0) & 0x3ff));
}
N unsigned short f5_6(struct S1_6 p0, short p1, double p2, float p3, int p4) {
  long long l0 = (((int)p0.m1 & 0xffff) ^ ((unsigned char)p4 & 0x3ff));
  unsigned short l1 = ((float)(-70 & 0x3fff) != (l0 ? p0.m1 : p2));
  l1 &= p0.m0;
  p0 = p0;
  p4 ^= ((unsigned char)-99 ? p0.m0 : (p0.m1 == 5.0));
  return ((((p4 & 0xffff) * (l1 & 0x3ff)) & 0xffff) | ((p1 ? l0 : 16) & 0x3ff));
}
static double (*t_f2_6)(float, signed char, double, double) = f2_6;
static struct S1_6 (*t_f3_6)(int) = f3_6;
static unsigned char (*t_f4_6)(unsigned short, signed char, unsigned long long) = f4_6;
static unsigned short (*t_f5_6)(struct S1_6, short, double, float, int) = f5_6;
static void run_6(void) {
  printf("@6\n");
  printf("%lld\n", (long long)(*t_f5_6)((struct S1_6){.m0 = ((3.0 < 6.125) ? ((11 & 0xffff) | (11 & 0x3ff)) : (3.0 < 1.250f)), .m1 = (float)(11 & 0x3fff)}, (int)lim(3.0 + 3.0), 3.0, lim((float)3.0 - lim(3.0 * -3.375)), (int)lim(3.0 * 3.0)));
}

struct S1_7 { unsigned short m0; float m1; unsigned m2:13; signed char m3; int m4:13; };
N float f2_7(float p0, double p1, float p2) {
  float l0 = p2;
  float l1 = p1;
  unsigned long long l2 = (((28 < -249) & 0xffff) | (((51 & 0xffff) + (-249 & 0x3ff)) & 0x3ff));
  l2 &= (lim(l1 - l1) != lim(1.0 + p2));
  p2 = lim(p2 + (- lim(l0 + l0)));
  return lim((float)p2 - 9.500f);
}
N double f3_7(unsigned char p0, double p1, struct S1_7 p2, unsigned p3) {
  unsigned char l0 = ((int)p1 == ((p2.m3 & 0xffff) + (p2.m0 & 0x3ff)));
  struct S1_7 l1 = (struct S1_7){.m0 = -285, .m1 = (- (float)(122 & 0x3fff)), .m2 = (int)lim(p1 - -8.750f), .m3 = (p2.m1 <= (double)(-163 & 0x3fff)), .m4 = (((p1 == p1) & 0xffff) + (p2.m4 & 0x3ff))};
  struct S1_7 *q1 = &l1;
  for (int i0 = 0; i0 < 3; i0++) {
    p2.m4 &= (((p2.m1 != -4.250f) & 0xffff) + ((unsigned)p0 & 0x3ff));
    q1->m1 = lim(q1->m1 + p2.m1); }
  p2.m4 = (lim(p2.m1 + p2.m1) != lim(1.0 + l1.m1));
  l1 = (struct S1_7){.m0 = (unsigned long long)(0.375 > l1.m1), .m1 = lim(8.875 - l1.m1), .m2 = ((p2.m0 & 0xffff) ^ (((l0 & 0xffff) + (p2.m3 & 0x3ff)) & 0x3ff)), .m3 = -277, .m4 = l1.m2};
  q1->m4 |= ((p0 & 0xffff) ^ ((q1->m1 != l1.m1) & 0x3ff));
  return l1.m1;
}
static float (*t_f2_7)(float, double, float) = f2_7;
static double (*t_f3_7)(unsigned char, double, struct S1_7, unsigned) = f3_7;
static void run_7(void) {
  printf("@7\n");
  printf("%g\n", f2_7(lim(lim(0.0 + 0.0) * (float)(-88 & 0x3fff)), (float)(((-3 & 0xffff) | (-3 & 0x3ff)) & 0x3fff), lim(lim(1.500 + 0.0) - (float)0.0)));
}

struct S1_8 { unsigned m0:7; double m1; };
struct S2_8 { int m0; signed char m1; };
struct S3_8 { short m0; unsigned m1; int m2:11; };
N unsigned f4_8(float p0) {
  double l0 = lim(lim(p0 + p0) + (299 ? -1.625f : p0));
  struct S2_8 l1 = (struct S2_8){.m0 = (lim(2.375f - l0) != (276 ? 5.125f : p0)), .m1 = -81};
  struct S3_8 l2 = (struct S3_8){.m0 = 106, .m1 = (((7.0 < 1.0) & 0xff) / 2), .m2 = (l1.m0 ? l1.m0 : l1.m1)};
  if (((((99 & 0xffff) ^ (l2.m1 & 0x3ff)) & 0xff) / 1)) {
    l0 = (float)(l1.m0 ? p0 : p0); } else {
    l0 = lim(l0 + lim(lim(l0 - 2.0) * p0)); }
  return l1.m0;
}
N float f5_8(unsigned long long p0, int p1, struct S1_8 p2, signed char p3) {
}
N float f6_8(struct S1_8 p0, unsigned char p1, double p2, struct S1_8 p3, signed char p4) {
  double l0 = lim((double)(p1 & 0x3fff) * p3.m1);
  p4 |= ((signed char)p3.m0 == (p1 ? p4 : p0.m0));
  p0 = (struct S1_8){.m0 = ((p0.m0 & 0xffff) ^ ((int)p2 & 0x3ff)), .m1 = (float)(p0.m0 & 0x3fff)};
  p3.m0 = -9;
  p4 &= ((p3.m0 & 0xff) << 7);
  return (double)((unsigned)p4 & 0x3fff);
}
N struct S1_8 f7_8(unsigned long long p0, double p1, double p2) {
  struct S3_8 l0 = (struct S3_8){.m0 = (((p0 & 0xffff) ^ (p0 & 0x3ff)) ? (-289 < p0) : (p1 > p1)), .m1 = ((p0 & 0xffff) | (((p0 & 0xffff) + (p0 & 0x3ff)) & 0x3ff)), .m2 = p0};
  struct S3_8 *q0 = &l0;
  return (struct S1_8){.m0 = (((p1 >= 0.125) & 0xffff) | (-49 & 0x3ff)), .m1 = lim(lim(5.0 * 9.750f) + 5.0)};
}
static unsigned (*t_f4_8)(float) = f4_8;
static float (*t_f5_8)(unsigned long long, int, struct S1_8, signed char) = f5_8;
static float (*t_f6_8)(struct S1_8, unsigned char, double, struct S1_8, signed char) = f6_8;
static struct S1_8 (*t_f7_8)(unsigned long long, double, double) = f7_8;
static void run_8(void) {
  printf("@8\n");
  { struct S1_8 x = f7_8((lim(1.5 - 1.5) != (float)1.5), lim(lim(1.5 - 3.0) - 1.5), ((unsigned)-22 ? 1.5 : 1.5)); printf("%lld %g\n", (long long)x.m0, x.m1); }
  { struct S1_8 x = (*t_f7_8)(11, (190 ? lim(3.0 + 3.0) : (float)3.0), (11 ? 3.0 : (double)-9.375f)); printf("%lld %g\n", (long long)x.m0, x.m1); }
}

struct S1_9 { unsigned m0:12; unsigned m1; long long m2; };
N signed char f2_9(unsigned short p0, struct S1_9 p1, struct S1_9 p2, float p3, unsigned short p4, double p5, short p6, double p7) {
  float l0 = lim(lim(p3 * p3) - lim(p3 * p5));
  short l1 = (((p1.m2 & 0xffff) * (p1.m1 & 0x3ff)) ? -142 : p4);
  l0 = lim(l0 + 1.0);
  for (int i1 = 0; i1 < 4; i1++) {
    l1 = (p5 > lim(l0 * 4.0));
    l0 = p7; }
  return ((-107 & 0xff) / 6);
}
N unsigned long long f3_9(void) {
  return ((((14 & 0xffff) ^ (95 & 0x3ff)) & 0xffff) | (((265 & 0xffff) | (139 & 0x3ff)) & 0x3ff));
}
N int f4_9(unsigned char p0, double p1, unsigned p2, unsigned long long p3, short p4, unsigned p5, double p6) {
  signed char l0 = (int)lim(5.0 + p1);
  signed char l1 = ((int)p6 ? ((61 & 0xffff) * (p3 & 0x3ff)) : p2);
  p2 &= ((p4 ? p5 : l0) ? (int)l1 : ((p2 & 0xffff) - (-85 & 0x3ff)));
  for (int i1 = 0; i1 < 2; i1++) {
    l0 |= (unsigned)((i1 & 0xffff) | (l1 & 0x3ff));
    p2 = ((((9 & 0xffff) - (p4 & 0x3ff)) & 0xff) >> 8); }
  l1 = f2_9((lim(p6 * p1) >= 7.0), (struct S1_9){.m0 = ((p6 < p6) ? 24 : ((p4 & 0xffff) - (p0 & 0x3ff))), .m1 = (int)p6, .m2 = (long long)(p4 != p4)}, (struct S1_9){.m0 = (unsigned short)((p2 & 0xff) << 2), .m1 = p4, .m2 = p4}, p6, (int)(double)p6, p1, (((unsigned)p2 & 0xffff) | ((unsigned char)p2 & 0x3ff)), lim(p1 + (float)(-161 & 0x3fff)));
  p4 |= p0;
  for (int i4 = 0; i4 < 4; i4++) {
    p2 ^= (int)lim(1.875 - 2.0);
    p4 &= ((p1 >= p1) ? ((168 & 0xff) >> 6) : (p3 ? p0 : p3)); }
  return l0;
}
static signed char (*t_f2_9)(unsigned short, struct S1_9, struct S1_9, float, unsigned short, double, short, double) = f2_9;
static unsigned long long (*t_f3_9)(void) = f3_9;
static int (*t_f4_9)(unsigned char, double, unsigned, unsigned long long, short, unsigned, double) = f4_9;
static void run_9(void) {
}

struct S1_10 { double m0[1]; signed char m1; unsigned m2; };
N float f2_10(long long p0, int p1, unsigned p2, unsigned p3, float p4) {
  float l0 = (float)(float)p4;
  unsigned char l1 = p1;
  p4 = lim(p4 * lim(lim(l0 - 5.0) - 0.0));
  return (double)(((129 & 0xffff) + (-160 & 0x3ff)) & 0x3fff);
}
N double f3_10(struct S1_10 p0, unsigned long long p1, unsigned short p2, short p3, unsigned char p4, float p5, short p6) {
  long long l0 = (int)(int)p5;
  unsigned l1 = ((p3 & 0xffff) * ((p4 >= p0.m1) & 0x3ff));
  p6 ^= ((-178 ? p0.m0[0] : p5) <= (p4 ? p0.m0[0] : p0.m0[0]));
  p0.m1 ^= (p5 <= p5);
  p2 |= 31;
  p0 = (struct S1_10){.m0 = {lim((p0.m2 ? p5 : p5) + (p4 ? p5 : -1.375f))}, .m1 = p4, .m2 = (((p0.m2 == p0.m1) & 0xffff) ^ (50 & 0x3ff))};
  return lim(lim(5.500 + 0.0) + (float)p0.m0[0]);
}
N int f4_10(void) {
  float l0 = 0.0;
  short l1 = (unsigned char)((-128 & 0xffff) + (66 & 0x3ff));
  for (int i0 = 0; i0 < 2; i0++) {
    l0 = f2_10((int)(float)-8.375, 181, ((i0 ? 3.0 : l0) > (double)(l1 & 0x3fff)), ((55 & 0xff) << 7), lim(l0 * l0));
    l1 |= (((unsigned long long)170 & 0xff) % 3); }
  l1 &= l1;
  l0 = (float)(((l1 & 0xff) / 3) & 0x3fff);
  return (signed char)((l1 & 0xffff) + (-132 & 0x3ff));
}
N signed char f5_10(int p0, double p1) {
  signed char l0 = (unsigned char)((p0 & 0xffff) - (p0 & 0x3ff));
  signed char l1 = (p1 > lim(p1 * p1));
  p1 = f3_10((struct S1_10){.m0 = {(double)lim(p1 - p1)}, .m1 = p0, .m2 = (int)(double)(l0 & 0x3fff)}, ((((l0 & 0xffff) | (l0 & 0x3ff)) & 0xff) / 6), (((l1 & 0xff) % 2) != 209), ((p0 & 0xff) >> 7), (int)lim(p1 + p1), ((p1 != 0.0) ? p1 : (p0 ? p1 : 6.0)), ((((-42 & 0xff) << 3) & 0xff) % 2));
  if (l1) {
    l0 &= 24; } else {
    l1 &= (((245 == -186) & 0xffff) | ((l0 < l0) & 0x3ff)); }
  return l1;
}
static float (*t_f2_10)(long long, int, unsigned, unsigned, float) = f2_10;
static double (*t_f3_10)(struct S1_10, unsigned long long, unsigned short, short, unsigned char, float, short) = f3_10;
static int (*t_f4_10)(void) = f4_10;
static signed char (*t_f5_10)(int, double) = f5_10;
static void run_10(void) {
  printf("@10\n");
  printf("%g\n", f2_10(((-3 != -3) < (int)3), ((259 & 0xffff) - ((int)-3 & 0x3ff)), -3, (((unsigned long long)-3 & 0xffff) * (((-133 & 0xffff) * (-3 & 0x3ff)) & 0x3ff)), (- lim(0.0 * 0.0))));
  printf("%g\n", f2_10(4, ((4 & 0xff) >> 7), (long long)((4 & 0xffff) + (281 & 0x3ff)), -298, 1.5));
}

struct S1_11 { double m0[1]; short m1; unsigned m2:6; };
struct S2_11 { unsigned m0; };
N unsigned char f3_11(signed char p0, double p1, long long p2, double p3, double p4, signed char p5, double p6) {
  struct S1_11 l0 = (struct S1_11){.m0 = {lim((p0 ? 6.625 : p6) * lim(0.0 * p4))}, .m1 = (((p5 ? p5 : 18) & 0xffff) - ((p5 ? -285 : -193) & 0x3ff)), .m2 = ((((p5 & 0xffff) * (p2 & 0x3ff)) & 0xff) / 8)};
  struct S2_11 l1 = (struct S2_11){.m0 = (unsigned long long)(short)p2};
  if (((((l0.m2 & 0xffff) - (l0.m2 & 0x3ff)) & 0xffff) ^ ((p5 != p0) & 0x3ff))) {
    l1 = (struct S2_11){.m0 = (lim(p4 * l0.m0[0]) != lim(p6 + l0.m0[0]))}; } else {
    l0 = l0; }
  return ((int)p3 ? l0.m1 : (p2 >= l0.m2));
}
N double f4_11(unsigned char p0) {
  struct S2_11 l0 = (struct S2_11){.m0 = (((p0 < -67) & 0xffff) - (((p0 & 0xffff) - (p0 & 0x3ff)) & 0x3ff))};
  struct S2_11 *q0 = &l0;
}
N struct S1_11 f5_11(struct S1_11 p0, double p1, double p2, short p3) {
  struct S2_11 l0 = (struct S2_11){.m0 = p0.m1};
  float l1 = lim(lim(p0.m0[0] * -9.375) * lim(3.750f * p0.m0[0]));
  short l2 = ((-163 & 0xffff) | (((p0.m1 & 0xff) >> 4) & 0x3ff));
}
static unsigned char (*t_f3_11)(signed char, double, long long, double, double, signed char, double) = f3_11;
static double (*t_f4_11)(unsigned char) = f4_11;
static struct S1_11 (*t_f5_11)(struct S1_11, double, double, short) = f5_11;
static void run_11(void) {
}

struct S1_12 { float m0; short m1; };
struct S2_12 { signed char m0; };
struct S3_12 { double m0; unsigned char m1; };
N unsigned short f4_12(void) {
  int l0 = (((6 != -133) & 0xffff) - (100 & 0x3ff));
  l0 |= (int)lim(4.375f + 4.0);
  l0 &= (((-199 >= l0) & 0xff) / 4);
  return ((((l0 & 0xffff) ^ (-180 & 0x3ff)) & 0xffff) - ((int)8.375 & 0x3ff));
}
N unsigned long long f5_12(unsigned p0, unsigned long long p1, short p2, float p3, long long p4) {
  short l0 = ((p1 & 0xffff) | ((unsigned)p2 & 0x3ff));
  struct S1_12 l1 = (struct S1_12){.m0 = (double)(l0 & 0x3fff), .m1 = ((p4 & 0xffff) - ((int)168 & 0x3ff))};
  l1 = (struct S1_12){.m0 = 3.0, .m1 = (int)lim(p3 + p3)};
  p3 = lim(p3 * lim((- -6.625) - lim(l1.m0 * p3)));
  p2 = (int)(p2 ? 8.0 : l1.m0);
  l1 = l1;
  p4 ^= (((p1 ? 29 : p2) & 0xffff) - (p2 & 0x3ff));
  return ((((p4 & 0xff) << 7) & 0xffff) ^ (p1 & 0x3ff));
}
N struct S3_12 f6_12(unsigned short p0, unsigned char p1) {
  unsigned l0 = ((((p1 & 0xffff) ^ (p1 & 0x3ff)) & 0xffff) * ((unsigned long long)p0 & 0x3ff));
  l0 = (((p0 ? p0 : p0) & 0xffff) * ((signed char)l0 & 0x3ff));
  p1 &= ((((p0 & 0xffff) - (p1 & 0x3ff)) & 0xffff) ^ ((6.000f < 5.0) & 0x3ff));
  return (struct S3_12){.m0 = 2.0, .m1 = (p0 >= ((266 & 0xff) % 1))};
}
N struct S3_12 f7_12(unsigned long long p0, unsigned short p1) {
  double l0 = (- 9.250);
  int l1 = 242;
  p1 = f4_12();
  p1 |= ((-197 & 0xffff) * ((p1 >= l1) & 0x3ff));
  return f6_12((int)-1.125, ((p0 ? 6.500 : l0) > l0));
}
static unsigned short (*t_f4_12)(void) = f4_12;
static unsigned long long (*t_f5_12)(unsigned, unsigned long long, short, float, long long) = f5_12;
static struct S3_12 (*t_f6_12)(unsigned short, unsigned char) = f6_12;
static struct S3_12 (*t_f7_12)(unsigned long long, unsigned short) = f7_12;
static void run_12(void) {
  printf("@12\n");
  { struct S3_12 x = f7_12((((4 & 0xffff) | (171 & 0x3ff)) ? -160 : ((214 & 0xffff) * (4 & 0x3ff))), (int)-3.625); printf("%g %lld\n", x.m0, (long long)x.m1); }
  { struct S3_12 x = (*t_f7_12)((11 >= (int)11), (((265 ? 11 : -151) & 0xffff) + (-113 & 0x3ff))); printf("%g %lld\n", x.m0, (long long)x.m1); }
}

struct S1_13 { short m0; long long m1; float m2; };
N double f2_13(struct S1_13 p0, short p1, float p2, float p3) {
  unsigned char l0 = -75;
  for (int i0 = 0; i0 < 4; i0++) {
    p0.m0 ^= i0;
    p2 = ((p0.m0 ? p0.m0 : 140) ? (p1 ? p3 : -5.625) : p0.m2); }
  p3 = lim(p3 * lim(lim(-7.375f * p3) - lim(p2 * p3)));
  p0 = (struct S1_13){.m0 = ((((p0.m1 & 0xffff) | (-91 & 0x3ff)) & 0xff) % 1), .m1 = (unsigned)(p0.m1 ? 277 : p1), .m2 = p3};
  p0.m2 = lim(p0.m2 + lim(lim(p2 + p2) - lim(p3 * p0.m2)));
  p0.m0 = ((float)p2 == (p1 ? p0.m2 : 8.0));
  return lim(lim(p2 * p3) * p3);
}
N float f3_13(float p0, unsigned long long p1, int p2, long long p3, float p4, float p5) {
  int l0 = ((p3 & 0xffff) - (((3 & 0xffff) - (p3 & 0x3ff)) & 0x3ff));
  unsigned long long l1 = p3;
  p3 ^= ((l0 ? p0 : p5) != (-19 ? p4 : p5));
}
N signed char f4_13(float p0, long long p1) {
  signed char l0 = ((p1 & 0xffff) ^ (((p1 & 0xffff) + (p1 & 0x3ff)) & 0x3ff));
  for (int i0 = 0; i0 < 2; i0++) {
    l0 |= p1;
    l0 = p1; }
  l0 = (int)lim(2.0 + 1.875f);
  return (((l0 & 0xffff) + (p1 & 0x3ff)) ? (p0 == p0) : (int)p0);
}
N float f5_13(void) {
  return (127 ? 1.125f : lim(8.0 + 9.375f));
}
N unsigned long long f6_13(unsigned short p0, struct S1_13 p1, unsigned long long p2, float p3) {
  unsigned char l0 = (int)(p0 != -42);
  float l1 = 9.625f;
  p1 = (struct S1_13){.m0 = (((p1.m2 == 0.0) & 0xffff) | ((p2 ? p1.m0 : p1.m1) & 0x3ff)), .m1 = (int)p1.m2, .m2 = lim((- -2.750) - lim(p1.m2 - p3))};
  p1 = p1;
  return (((p2 & 0xffff) - (p1.m0 & 0x3ff)) >= ((-155 & 0xffff) * (p1.m0 & 0x3ff)));
}
static double (*t_f2_13)(struct S1_13, short, float, float) = f2_13;
static float (*t_f3_13)(float, unsigned long long, int, long long, float, float) = f3_13;
static signed char (*t_f4_13)(float, long long) = f4_13;
static float (*t_f5_13)(void) = f5_13;
static unsigned long long (*t_f6_13)(unsigned short, struct S1_13, unsigned long long, float) = f6_13;
static void run_13(void) {
}

struct S1_14 { unsigned char m0; unsigned m1; long long m2; signed char m3; };
N unsigned char f2_14(unsigned long long p0, short p1) {
  double l0 = ((short)p0 ? (double)(p0 & 0x3fff) : lim(6.0 + 5.0));
  int l1 = (((unsigned char)p1 & 0xffff) * ((-158 ? p1 : p1) & 0x3ff));
  struct S1_14 l2 = (struct S1_14){.m0 = (((214 & 0xffff) | (-117 & 0x3ff)) ? l1 : (l1 < l1)), .m1 = ((((-96 & 0xffff) - (l1 & 0x3ff)) & 0xff) << 2), .m2 = l1, .m3 = (int)(double)l0};
  l2 = (struct S1_14){.m0 = (int)(double)(22 & 0x3fff), .m1 = (((l2.m2 ? l2.m0 : p1) & 0xffff) | ((83 >= l1) & 0x3ff)), .m2 = (int)lim(-5.250f - l0), .m3 = (int)l0};
  l2.m3 |= ((double)l0 <= l0);
  return ((l0 == l0) >= ((227 & 0xffff) * (-272 & 0x3ff)));
}
N long long f3_14(void) {
  double l0 = lim(4.0 + (float)(-92 & 0x3fff));
  unsigned l1 = (unsigned long long)((43 & 0xffff) ^ (1 & 0x3ff));
  float l2 = (float)((int)-7.875 & 0x3fff);
  l1 &= l1;
  l1 = (int)lim(1.125 + l0);
  return (short)((l1 & 0xffff) ^ (52 & 0x3ff));
}
N double f4_14(unsigned char p0, unsigned char p1) {
}
N short f5_14(struct S1_14 p0) {
  unsigned long long l0 = p0.m0;
  unsigned l1 = (unsigned long long)(int)6.750f;
  signed char l2 = ((((p0.m2 & 0xffff) ^ (p0.m0 & 0x3ff)) & 0xff) >> 4);
  p0 = (struct S1_14){.m0 = (150 >= (p0.m3 ? l1 : l1)), .m1 = ((((p0.m0 & 0xff) % 2) & 0xffff) | (((p0.m1 & 0xffff) | (-281 & 0x3ff)) & 0x3ff)), .m2 = p0.m2, .m3 = p0.m1};
  p0.m1 &= (unsigned short)(int)-1.250;
  return (((l1 & 0xff) << 3) ? (l2 ? 184 : 24) : (int)1.0);
}
N unsigned char f6_14(double p0, double p1, unsigned char p2, double p3, long long p4, double p5, double p6, double p7) {
  unsigned long long l0 = -27;
  unsigned short l1 = ((double)(p2 & 0x3fff) > 0.0);
  float l2 = p0;
  for (int i0 = 0; i0 < 1; i0++) {
    p5 = f4_14((int)p7, ((p4 != l1) < (unsigned long long)l1));
    l0 ^= (lim(p0 * p6) == p7); }
  for (int i1 = 0; i1 < 1; i1++) {
    p1 = lim(p1 - (float)((unsigned short)p4 & 0x3fff));
    p5 = f4_14((((p2 ? 66 : p4) & 0xff) / 1), (((p6 == p6) & 0xffff) - (((-48 & 0xffff) - (p2 & 0x3ff)) & 0x3ff))); }
  p3 = lim(lim(p6 - p7) - p1);
  return ((((85 & 0xffff) - (-201 & 0x3ff)) & 0xff) << 8);
}
static unsigned char (*t_f2_14)(unsigned long long, short) = f2_14;
static long long (*t_f3_14)(void) = f3_14;
static double (*t_f4_14)(unsigned char, unsigned char) = f4_14;
static short (*t_f5_14)(struct S1_14) = f5_14;
static unsigned char (*t_f6_14)(double, double, unsigned char, double, long long, double, double, double) = f6_14;
static void run_14(void) {
  printf("@14\n");
  printf("%lld\n", (long long)f2_14(-3, (((unsigned)-3 & 0xffff) - (-3 & 0x3ff))));
  printf("%lld\n", (long long)(*t_f5_14)((struct S1_14){.m0 = ((short)-77 ? (int)3.0 : 128), .m1 = 252, .m2 = ((((-292 & 0xffff) | (11 & 0x3ff)) & 0xff) >> 1), .m3 = 11}));
  printf("%lld\n", (long long)f6_14((float)0.0, (double)(((-3 & 0xffff) + (53 & 0x3ff)) & 0x3fff), -3, lim((-3 ? 0.0 : 0.0) + (double)(-3 & 0x3fff)), ((-3 & 0xffff) + ((int)7.0 & 0x3ff)), (((-3 & 0xffff) * (-3 & 0x3ff)) ? lim(0.0 - 0.0) : 0.0), 0.0, (float)(-3 ? 0.0 : 1.000)));
  printf("%lld\n", (long long)f6_14((float)lim(1.5 - 1.5), lim(1.5 * 1.5), ((((4 & 0xff) / 2) & 0xffff) ^ (((215 & 0xff) >> 6) & 0x3ff)), lim((double)-6.500f * lim(8.0 * 1.5)), 143, 1.5, (double)(4 ? 1.5 : 1.5), 1.5));
  printf("%lld\n", (long long)(*t_f6_14)(3.0, (((11 & 0xffff) + (11 & 0x3ff)) ? lim(-6.125f + 3.0) : 3.0), ((5 & 0xff) << 6), lim(lim(5.250 - 3.0) - (-289 ? 3.0 : 3.0)), (((-1.750 <= 3.0) & 0xffff) ^ ((11 != 11) & 0x3ff)), 3.0, lim((float)3.0 * lim(3.0 * 3.0)), 3.0));
}

struct S1_15 { double m0; short m1; unsigned m2:4; double m3; unsigned char m4; };
N float f2_15(int p0, long long p1, short p2) {
  unsigned short l0 = 196;
  float l1 = lim((- -4.750) + 0.0);
  if (p2) {
    p0 = (l0 ? p0 : (274 == p0)); } else {
    l0 = (((p2 == l0) & 0xff) >> 4); }
  return lim((float)8.0 * (p1 ? 8.0 : 1.0));
}
N double f3_15(double p0, struct S1_15 p1, double p2, long long p3, long long p4, unsigned p5, int p6) {
  unsigned long long l0 = (((int)p2 & 0xffff) - (p5 & 0x3ff));
  long long l1 = 171;
  double l2 = lim((- p0) - p0);
  l2 = (double)(((p1.m1 & 0xffff) + (p3 & 0x3ff)) & 0x3fff);
  p3 = (int)p2;
  return p2;
}
N unsigned long long f4_15(signed char p0, float p1, double p2, struct S1_15 p3, unsigned short p4) {
  float l0 = p1;
  double l1 = 4.0;
  int l2 = (((unsigned)p3.m1 & 0xffff) + (((-197 & 0xffff) * (p4 & 0x3ff)) & 0x3ff));
  p3.m2 = (((l0 == 6.625f) & 0xffff) | ((l1 == l0) & 0x3ff));
  if (((((l2 & 0xffff) - (p3.m2 & 0x3ff)) & 0xffff) + ((p3.m4 != l2) & 0x3ff))) {
    p3.m1 &= ((((p0 & 0xffff) - (l2 & 0x3ff)) & 0xff) % 1); } else {
    p3 = p3; }
  return (((-25 & 0xff) % 8) ? -2 : ((p0 & 0xffff) * (p4 & 0x3ff)));
}
N double f5_15(float p0, short p1, unsigned long long p2, unsigned long long p3) {
  float l0 = lim((168 ? p0 : p0) * (180 ? p0 : p0));
  struct S1_15 l1 = (struct S1_15){.m0 = (- (272 ? l0 : 8.0)), .m1 = (signed char)-172, .m2 = ((p1 & 0xffff) + ((signed char)p3 & 0x3ff)), .m3 = p0, .m4 = (((int)-5.625f & 0xff) >> 7)};
  l1.m0 = f3_15(3.0, l1, (- (float)(-207 & 0x3fff)), (l1.m3 != lim(l1.m3 * 7.625)), -10, (((137 ? p1 : p3) & 0xffff) | (((p3 & 0xff) << 5) & 0x3ff)), (((p2 ? p2 : p3) & 0xff) >> 5));
  p0 = f2_15(((signed char)l1.m2 < ((81 & 0xff) >> 4)), l1.m2, ((((p2 & 0xffff) - (p1 & 0x3ff)) & 0xffff) + (((l1.m1 & 0xff) >> 1) & 0x3ff)));
  return lim(lim(l1.m3 + l1.m3) - (double)(p1 & 0x3fff));
}
N unsigned f6_15(struct S1_15 p0, unsigned long long p1, float p2, int p3) {
  float l0 = p2;
  struct S1_15 l1 = p0;
  struct S1_15 *q1 = &l1;
  struct S1_15 l2 = l1;
  l2.m1 = (((l1.m2 & 0xffff) | (-98 & 0x3ff)) == ((q1->m1 & 0xffff) | (254 & 0x3ff)));
  return p1;
}
static float (*t_f2_15)(int, long long, short) = f2_15;
static double (*t_f3_15)(double, struct S1_15, double, long long, long long, unsigned, int) = f3_15;
static unsigned long long (*t_f4_15)(signed char, float, double, struct S1_15, unsigned short) = f4_15;
static double (*t_f5_15)(float, short, unsigned long long, unsigned long long) = f5_15;
static unsigned (*t_f6_15)(struct S1_15, unsigned long long, float, int) = f6_15;
static void run_15(void) {
  printf("@15\n");
}

struct S1_16 { float m0; float m1; short m2; unsigned char m3; };
struct S2_16 { signed char m0; signed char m1; };
N short f3_16(struct S1_16 p0, double p1) {
  struct S2_16 l0 = (struct S2_16){.m0 = (unsigned short)p0.m3, .m1 = (((p1 > 3.0) & 0xffff) * (p0.m3 & 0x3ff))};
  p0.m3 ^= (int)p0.m1;
  return ((p0.m2 & 0xff) % 3);
}
N double f4_16(signed char p0, unsigned char p1, double p2, signed char p3, unsigned short p4, unsigned long long p5, unsigned char p6, short p7) {
  int l0 = (((p1 ? p4 : -250) & 0xff) / 5);
  l0 &= (((p3 & 0xffff) + (p4 & 0x3ff)) != ((p3 & 0xffff) * (-101 & 0x3ff)));
  p6 = (((unsigned)p1 & 0xffff) * (-185 & 0x3ff));
  return lim(p2 - lim(p2 * p2));
}
N long long f5_16(void) {
  float l0 = lim(2.0 + lim(4.000f + 2.0));
  unsigned short l1 = (int)l0;
  l0 = l0;
  for (int i1 = 0; i1 < 3; i1++) {
    l1 &= (((l0 >= -8.000f) & 0xff) % 1);
    l1 |= ((l1 & 0xffff) ^ (((l1 & 0xff) / 7) & 0x3ff)); }
  return l1;
}
N unsigned long long f6_16(unsigned char p0, double p1, struct S1_16 p2, struct S1_16 p3, float p4, double p5, unsigned long long p6) {
  signed char l0 = ((-244 ? 284 : 248) >= ((p2.m2 & 0xffff) - (p2.m3 & 0x3ff)));
  struct S1_16 l1 = (struct S1_16){.m0 = (- p5), .m1 = p1, .m2 = ((((l0 & 0xff) << 8) & 0xffff) - ((p6 ? p0 : p0) & 0x3ff)), .m3 = p2.m2};
  p3.m1 = lim(lim(p4 - p2.m1) * p4);
  return (((l1.m0 != l1.m1) & 0xffff) + ((p6 ? l0 : l1.m3) & 0x3ff));
}
N signed char f7_16(unsigned p0, long long p1, int p2) {
  long long l0 = ((((p1 & 0xffff) * (p2 & 0x3ff)) & 0xffff) ^ ((int)2.0 & 0x3ff));
  for (int i0 = 0; i0 < 4; i0++) {
    p1 = f5_16();
    l0 = f5_16(); }
  p2 ^= ((((-46 & 0xffff) | (p1 & 0x3ff)) & 0xffff) - (p2 & 0x3ff));
  if (((((67 & 0xffff) ^ (p1 & 0x3ff)) & 0xffff) | (((-250 & 0xff) << 2) & 0x3ff))) {
    l0 = f5_16(); } else {
    l0 = f5_16(); }
  for (int i3 = 0; i3 < 3; i3++) {
    l0 = f5_16();
    p2 = ((p2 & 0xffff) * ((p2 ? l0 : p1) & 0x3ff)); }
  return ((p1 & 0xffff) | (((p0 & 0xff) >> 4) & 0x3ff));
}
static short (*t_f3_16)(struct S1_16, double) = f3_16;
static double (*t_f4_16)(signed char, unsigned char, double, signed char, unsigned short, unsigned long long, unsigned char, short) = f4_16;
static long long (*t_f5_16)(void) = f5_16;
static unsigned long long (*t_f6_16)(unsigned char, double, struct S1_16, struct S1_16, float, double, unsigned long long) = f6_16;
static signed char (*t_f7_16)(unsigned, long long, int) = f7_16;
static void run_16(void) {
  printf("%lld\n", (long long)(*t_f7_16)(11, (int)(double)3.0, ((((11 & 0xff) % 3) & 0xffff) * (11 & 0x3ff))));
}

struct S1_17 { short m0; unsigned m1:5; unsigned m2; unsigned short m3; int m4:11; };
N int f2_17(double p0, double p1) {
  struct S1_17 l0 = (struct S1_17){.m0 = (lim(-6.750f - p1) <= p1), .m1 = ((((-256 & 0xffff) + (-16 & 0x3ff)) & 0xffff) + (-106 & 0x3ff)), .m2 = (int)lim(p0 + p0), .m3 = (((-300 & 0xffff) | (31 & 0x3ff)) ? (-7 < 58) : (unsigned long long)-171), .m4 = (unsigned short)(-198 ? -167 : 278)};
  struct S1_17 *q0 = &l0;
  float l1 = lim((l0.m1 ? p0 : p0) * (q0->m2 ? p1 : p0));
  float l2 = p1;
  p0 = lim(p0 - lim(lim(p1 - l1) - -2.500f));
  q0->m3 ^= (int)l2;
  return (((short)l0.m3 & 0xffff) - ((q0->m0 == q0->m1) & 0x3ff));
}
N float f3_17(struct S1_17 p0, double p1, struct S1_17 p2, short p3, struct S1_17 p4, struct S1_17 p5, unsigned p6, unsigned long long p7) {
  float l0 = (double)(p5.m2 & 0x3fff);
  p5.m4 ^= (((15 & 0xffff) * (46 & 0x3ff)) ? ((p2.m3 & 0xffff) * (p4.m1 & 0x3ff)) : ((p2.m2 & 0xffff) ^ (p5.m2 & 0x3ff)));
  return (float)((int)p4.m2 & 0x3fff);
}
N struct S1_17 f4_17(struct S1_17 p0, short p1, double p2, double p3, signed char p4, int p5) {
  long long l0 = (int)p2;
  unsigned short l1 = (((86 < p5) & 0xffff) * ((int)p3 & 0x3ff));
  p4 = (((p3 <= 1.125f) & 0xffff) | (((-6 & 0xff) % 7) & 0x3ff));
  p4 = l0;
  p3 = lim(lim(p2 * p3) - lim(7.0 * p2));
  if ((((p0.m1 & 0xffff) + (p5 & 0x3ff)) ? p1 : (p0.m1 < p0.m2))) {
    p0.m1 = p4; } else {
    p5 = (lim(2.0 - p3) < (float)(p0.m0 & 0x3fff)); }
  return p0;
}
N struct S1_17 f5_17(int p0, signed char p1, int p2, short p3, long long p4, float p5, signed char p6) {
  float l0 = lim(lim(p5 + p5) - (- 5.0));
  unsigned l1 = ((((p1 & 0xffff) * (p3 & 0x3ff)) & 0xffff) - ((int)l0 & 0x3ff));
  for (int i0 = 0; i0 < 3; i0++) {
    l1 = p6;
    l1 |= ((143 & 0xffff) + ((-259 == l1) & 0x3ff)); }
  p0 = f2_17(p5, lim(lim(p5 * 2.000) * l0));
  l0 = lim(l0 - lim(lim(p5 * p5) * lim(l0 - l0)));
  return f4_17((struct S1_17){.m0 = (unsigned char)98, .m1 = ((19 & 0xffff) * ((p1 != p4) & 0x3ff)), .m2 = (unsigned)((l1 & 0xffff) - (l1 & 0x3ff)), .m3 = (((p3 & 0xffff) + (-164 & 0x3ff)) ? (unsigned)p3 : p6), .m4 = ((l1 & 0xff) / 1)}, p0, p5, (- lim(l0 * p5)), ((((p6 & 0xff) >> 5) & 0xffff) + (((p2 & 0xffff) + (p6 & 0x3ff)) & 0x3ff)), (((int)p3 & 0xffff) ^ ((p1 ? 156 : l1) & 0x3ff)));
}
static int (*t_f2_17)(double, double) = f2_17;
static float (*t_f3_17)(struct S1_17, double, struct S1_17, short, struct S1_17, struct S1_17, unsigned, unsigned long long) = f3_17;
static struct S1_17 (*t_f4_17)(struct S1_17, short, double, double, signed char, int) = f4_17;
static struct S1_17 (*t_f5_17)(int, signed char, int, short, long long, float, signed char) = f5_17;
static void run_17(void) {
  printf("@17\n");
  { struct S1_17 x = f5_17(((((4 & 0xff) << 3) & 0xff) / 8), ((((4 & 0xffff) | (4 & 0x3ff)) & 0xffff) * (4 & 0x3ff)), (unsigned char)(-160 >= 4), (((int)1.5 & 0xffff) + ((unsigned char)4 & 0x3ff)), 4, 1.5, 4); printf("%lld %lld %lld %lld %lld\n", (long long)x.m0, (long long)x.m1, (long long)x.m2, (long long)x.m3, (long long)x.m4); }
  { struct S1_17 x = (*t_f5_17)((((3.0 >= 3.0) & 0xffff) ^ (105 & 0x3ff)), ((11 & 0xff) >> 1), 11, ((((-92 & 0xffff) | (11 & 0x3ff)) & 0xffff) + ((-7.625f <= 3.0) & 0x3ff)), (short)((11 & 0xff) / 5), lim(3.0 * (double)(11 & 0x3fff)), ((((11 & 0xffff) ^ (-69 & 0x3ff)) & 0xff) << 3)); printf("%lld %lld %lld %lld %lld\n", (long long)x.m0, (long long)x.m1, (long long)x.m2, (long long)x.m3, (long long)x.m4); }
}

struct S1_18 { int m0:11; int m1:2; unsigned short m2[5]; };
struct S2_18 { long long m0; unsigned m1; };
N struct S1_18 f3_18(double p0, double p1, unsigned long long p2, struct S1_18 p3) {
  signed char l0 = (int)7.0;
  for (int i0 = 0; i0 < 3; i0++) {
    l0 ^= ((-83 & 0xff) >> 5);
    p3.m2[4] ^= (signed char)((63 & 0xffff) | (p2 & 0x3ff)); }
  p3.m2[0] ^= 289;
  p3.m2[1] = (p3.m1 ? 115 : -122);
  p3 = (struct S1_18){.m0 = (int)(double)(p3.m2[1] & 0x3fff), .m1 = (((p3.m2[3] & 0xffff) | (p3.m1 & 0x3ff)) < ((p2 & 0xffff) + (-47 & 0x3ff))), .m2 = {(((int)p1 & 0xff) / 7), (((22 & 0xff) / 5) ? ((246 & 0xffff) - (l0 & 0x3ff)) : (p3.m2[4] ? l0 : -16)), ((((p3.m2[4] & 0xffff) * (p3.m2[1] & 0x3ff)) & 0xff) % 4), p3.m2[2], ((int)-126 == ((p3.m2[3] & 0xffff) - (l0 & 0x3ff)))}};
  p3 = p3;
  return (struct S1_18){.m0 = 282, .m1 = ((p1 >= p1) ? (int)p0 : ((p3.m2[4] & 0xff) >> 2)), .m2 = {(((p3.m1 & 0xffff) * (l0 & 0x3ff)) != p3.m2[3]), ((-18 & 0xffff) + (p3.m2[2] & 0x3ff)), (int)lim(p1 - p0), (int)p0, 10}};
}
N unsigned short f4_18(float p0, short p1) {
  struct S2_18 l0 = (struct S2_18){.m0 = (signed char)(int)p0, .m1 = p1};
  float l1 = lim((double)5.0 - lim(p0 * p0));
  unsigned short l2 = -237;
  l0 = l0;
  for (int i1 = 0; i1 < 4; i1++) {
    l0 = (struct S2_18){.m0 = ((298 & 0xffff) | (((l2 & 0xffff) * (l2 & 0x3ff)) & 0x3ff)), .m1 = (l2 >= p1)};
    l2 = (unsigned char)(unsigned short)l0.m1; }
  return (int)p0;
}
N int f5_18(float p0, double p1, short p2, struct S2_18 p3) {
  struct S2_18 l0 = (struct S2_18){.m0 = ((((p2 & 0xffff) + (p2 & 0x3ff)) & 0xff) / 4), .m1 = ((((p3.m0 & 0xff) >> 1) & 0xff) / 4)};
  struct S2_18 *q0 = &l0;
  double l1 = 1.000;
  unsigned char l2 = (((p3.m0 & 0xffff) + (l0.m1 & 0x3ff)) < (p1 > -3.500f));
  l2 &= (((l2 ? q0->m0 : q0->m1) & 0xffff) + (l2 & 0x3ff));
  if ((((int)p1 & 0xffff) - (((-250 & 0xffff) | (l2 & 0x3ff)) & 0x3ff))) {
    l0.m1 &= p3.m0; } else {
    q0->m1 = ((-246 & 0xffff) * ((l1 <= p1) & 0x3ff)); }
  l2 |= (int)(signed char)p3.m1;
  l0 = l0;
  return l0.m1;
}
static struct S1_18 (*t_f3_18)(double, double, unsigned long long, struct S1_18) = f3_18;
static unsigned short (*t_f4_18)(float, short) = f4_18;
static int (*t_f5_18)(float, double, short, struct S2_18) = f5_18;
static void run_18(void) {
  printf("@18\n");
  printf("%lld\n", (long long)(*t_f4_18)(lim(-4.500 + lim(3.0 * 3.0)), (((11 != 11) & 0xff) % 4)));
  printf("%lld\n", (long long)f5_18((float)(((250 & 0xff) << 8) & 0x3fff), (float)(((-17 & 0xffff) * (-3 & 0x3ff)) & 0x3fff), -3, (struct S2_18){.m0 = (lim(4.875f + 0.0) != 0.0), .m1 = -3}));
  printf("%lld\n", (long long)f5_18(lim((170 ? 1.5 : 7.0) - 1.5), lim(1.5 - lim(1.5 - 2.0)), (int)1.5, (struct S2_18){.m0 = ((4 & 0xffff) | ((int)1.5 & 0x3ff)), .m1 = 4}));
  printf("%lld\n", (long long)(*t_f5_18)((float)((291 ? -44 : 11) & 0x3fff), 3.0, 11, (struct S2_18){.m0 = 11, .m1 = ((((-59 & 0xffff) | (11 & 0x3ff)) & 0xffff) + ((3.0 <= 8.0) & 0x3ff))}));
}

struct S1_19 { int m0; };
struct S2_19 { short m0; unsigned char m1[3]; long long m2; struct S1_19 m3; };
struct S3_19 { signed char m0; };
N unsigned long long f4_19(void) {
  struct S2_19 l0 = (struct S2_19){.m0 = ((-222 & 0xff) % 1), .m1 = {(69 ? -136 : (2.0 > 3.0)), (signed char)((194 & 0xff) % 6)}, .m2 = (lim(2.0 * -2.125) < lim(3.125 - -9.125)), .m3 = (struct S1_19){.m0 = (int)1.0}};
  struct S2_19 *q0 = &l0;
  l0.m0 ^= (((44 & 0xffff) | (-10 & 0x3ff)) >= (short)q0->m1[0]);
  l0.m0 |= (lim(8.0 * 4.0) == lim(6.125 * 4.0));
  q0->m1[1] = (unsigned long long)((q0->m1[1] & 0xffff) | (l0.m2 & 0x3ff));
  l0.m2 = (((-154 & 0xffff) + (q0->m1[1] & 0x3ff)) ? ((-15 & 0xffff) * (l0.m1[0] & 0x3ff)) : q0->m1[0]);
  q0->m0 = q0->m1[1];
  return ((-8.750 >= 5.0) < (1.0 != -3.750f));
}
N unsigned short f5_19(double p0, float p1, struct S2_19 p2, double p3, unsigned short p4, signed char p5, struct S3_19 p6, struct S2_19 p7) {
  unsigned char l0 = p7.m1[2];
  p7.m3.m0 &= (((p0 <= p1) & 0xffff) * (l0 & 0x3ff));
  p7.m1[0] = ((((p4 & 0xffff) + (p2.m3.m0 & 0x3ff)) & 0xffff) + ((signed char)-44 & 0x3ff));
  if (((-256 & 0xffff) ^ (p7.m1[0] & 0x3ff))) {
    p2.m1[0] = (long long)((p2.m0 & 0xffff) ^ (p7.m1[0] & 0x3ff)); } else {
    p4 ^= ((p7.m1[2] ? p2.m3.m0 : p2.m1[2]) == (-268 ? 128 : p7.m2)); }
  return (int)(double)(p2.m0 & 0x3fff);
}
N double f6_19(struct S1_19 p0, double p1, float p2, float p3, double p4, struct S2_19 p5, unsigned short p6, long long p7) {
  struct S1_19 l0 = (struct S1_19){.m0 = ((p5.m2 ? -221 : 118) < p5.m1[2])};
  struct S2_19 l1 = p5;
  struct S2_19 *q1 = &l1;
  float l2 = (float)(((l1.m1[2] & 0xff) % 2) & 0x3fff);
  q1->m1[1] = ((280 & 0xff) / 1);
  l1.m1[0] |= (lim(3.250 + l2) <= lim(p4 * l2));
  p2 = (float)lim(0.250f - p1);
  p5.m1[0] = ((-7 ? l1.m1[0] : 1) < (q1->m3.m0 < l0.m0));
  p5.m0 ^= p0.m0;
  return lim(lim(p1 + l2) + lim(l2 * p2));
}
static unsigned long long (*t_f4_19)(void) = f4_19;
static unsigned short (*t_f5_19)(double, float, struct S2_19, double, unsigned short, signed char, struct S3_19, struct S2_19) = f5_19;
static double (*t_f6_19)(struct S1_19, double, float, float, double, struct S2_19, unsigned short, long long) = f6_19;
static void run_19(void) {
  printf("@19\n");
  printf("%lld\n", (long long)(*t_f5_19)((float)(((11 & 0xff) << 7) & 0x3fff), (- lim(3.0 + 3.0)), (struct S2_19){.m0 = 11, .m1 = {11}, .m2 = (unsigned long long)(11 != 11), .m3 = (struct S1_19){.m0 = (((284 ? 11 : 221) & 0xffff) ^ ((3.0 > 3.0) & 0x3ff))}}, 3.0, (((-172 & 0xffff) * (237 & 0x3ff)) ? ((11 & 0xffff) ^ (11 & 0x3ff)) : (3.0 < 5.0)), (((unsigned char)-20 & 0xffff) | (((11 & 0xffff) | (11 & 0x3ff)) & 0x3ff)), (struct S3_19){.m0 = 11}, (struct S2_19){.m0 = (unsigned long long)(unsigned long long)11, .m1 = {((((11 & 0xffff) | (11 & 0x3ff)) & 0xffff) - (((-42 & 0xffff) ^ (-82 & 0x3ff)) & 0x3ff))}, .m2 = -226, .m3 = (struct S1_19){.m0 = (((11 == 11) & 0xffff) + ((11 < 11) & 0x3ff))}}));
  printf("%g\n", f6_19((struct S1_19){.m0 = -3}, 0.0, 0.250f, (double)((-3 ? -3 : -3) & 0x3fff), -6.250, (struct S2_19){.m0 = ((-3 & 0xffff) + ((0.0 > 6.0) & 0x3ff)), .m1 = {((-3 & 0xffff) | ((-3 ? -3 : -3) & 0x3ff))}, .m2 = (int)5.0, .m3 = (struct S1_19){.m0 = (((-3 & 0xff) / 2) >= (-49 ? -270 : -3))}}, (((-3 & 0xffff) - (-3 & 0x3ff)) >= (int)0.0), (int)lim(0.0 * 0.0)));
  printf("%g\n", f6_19((struct S1_19){.m0 = (((4 ? 4 : 4) & 0xff) / 1)}, (4 ? lim(1.5 - 1.5) : lim(1.5 * 1.5)), 1.5, (- (float)(-195 & 0x3fff)), 1.5, (struct S2_19){.m0 = 4, .m1 = {(int)lim(1.5 * 2.875f), (lim(1.5 + 1.5) < lim(1.5 * 1.5)), ((4 & 0xffff) + ((4 ? 4 : 4) & 0x3ff))}, .m2 = (((4 & 0xffff) - (4 & 0x3ff)) == 4), .m3 = (struct S1_19){.m0 = (int)lim(1.5 - 1.5)}}, 281, (unsigned)4));
  printf("%g\n", (*t_f6_19)((struct S1_19){.m0 = (11 == ((11 & 0xffff) + (11 & 0x3ff)))}, 7.625f, (double)((11 < 11) & 0x3fff), ((int)3.0 ? lim(3.0 * 3.0) : -4.875), lim(3.0 + (- 3.0)), (struct S2_19){.m0 = -160, .m1 = {((11 ? 3.0 : 3.0) == lim(3.0 + 3.0))}, .m2 = (unsigned)(-6.875f >= 1.375f), .m3 = (struct S1_19){.m0 = 11}}, (lim(-8.125f * 3.0) <= (float)(11 & 0x3fff)), (((-19 != 11) & 0xffff) | (11 & 0x3ff))));
}

struct S1_21 { int m0:11; unsigned m1[5]; float m2; };
N int f2_21(double p0, double p1, signed char p2, unsigned long long p3, unsigned short p4, unsigned char p5, unsigned long long p6, float p7) {
  double l0 = lim((- 4.0) - (-47 ? 7.0 : p7));
  unsigned short l1 = 20;
  p7 = l0;
  p4 ^= (unsigned)(l1 ? p5 : 163);
  l0 = lim(lim(l0 - p7) - (116 ? 8.0 : p7));
}
N short f3_21(unsigned char p0, float p1, struct S1_21 p2, struct S1_21 p3, unsigned long long p4, short p5, unsigned short p6) {
  unsigned short l0 = ((((p2.m1[0] & 0xffff) * (166 & 0x3ff)) & 0xffff) | (((p2.m1[4] & 0xff) % 8) & 0x3ff));
  p3 = p2;
  p3.m0 ^= (int)(float)4.625;
  for (int i2 = 0; i2 < 3; i2++) {
    p2.m1[1] = p4;
    p6 = p4; }
  for (int i3 = 0; i3 < 1; i3++) {
    p2.m1[0] &= (((p3.m1[4] & 0xffff) ^ (-201 & 0x3ff)) ? (p2.m1[1] == -231) : p3.m1[1]);
    p4 = ((p3.m1[1] & 0xffff) + (((p2.m1[0] & 0xffff) * (p4 & 0x3ff)) & 0x3ff)); }
  p2 = (struct S1_21){.m0 = (2.0 > -3.625), .m1 = {(((l0 & 0xffff) + (p3.m1[2] & 0x3ff)) ? ((p2.m1[0] & 0xff) << 6) : ((288 & 0xff) / 5))}, .m2 = (double)(double)(l0 & 0x3fff)};
  return (((p3.m1[2] & 0xff) / 2) != (-281 == 106));
}
N double f4_21(long long p0, struct S1_21 p1, unsigned long long p2, struct S1_21 p3, double p4, short p5, float p6) {
  struct S1_21 l0 = (struct S1_21){.m0 = ((- 3.0) < (p1.m1[2] ? p3.m2 : p1.m2)), .m1 = {(int)p4, ((int)p3.m1[3] == (int)p1.m2), (int)(p5 ? p4 : p1.m2)}, .m2 = lim(p1.m2 * lim(p3.m2 * p6))};
  struct S1_21 *q0 = &l0;
  signed char l1 = ((-140 & 0xffff) | (l0.m1[1] & 0x3ff));
  p5 = (lim(8.0 + l0.m2) > (265 ? p1.m2 : q0->m2));
  *q0 = *q0;
  return lim((float)(p1.m0 & 0x3fff) * (float)5.250f);
}
N double f5_21(unsigned long long p0, float p1, signed char p2) {
  unsigned char l0 = (short)p2;
  float l1 = (- lim(p1 * p1));
  l0 |= (((int)l1 & 0xffff) - ((unsigned long long)p2 & 0x3ff));
  return lim(p1 + (p0 ? l1 : l1));
}
static int (*t_f2_21)(double, double, signed char, unsigned long long, unsigned short, unsigned char, unsigned long long, float) = f2_21;
static short (*t_f3_21)(unsigned char, float, struct S1_21, struct S1_21, unsigned long long, short, unsigned short) = f3_21;
static double (*t_f4_21)(long long, struct S1_21, unsigned long long, struct S1_21, double, short, float) = f4_21;
static double (*t_f5_21)(unsigned long long, float, signed char) = f5_21;
static void run_21(void) {
  printf("@21\n");
  printf("%g\n", (*t_f5_21)((((11 & 0xffff) - (11 & 0x3ff)) ? ((11 & 0xffff) * (11 & 0x3ff)) : 11), (float)(11 & 0x3fff), ((11 & 0xffff) | (((11 & 0xff) % 2) & 0x3ff))));
}

struct S1_23 { int m0:8; double m1; int m2:1; short m3; short m4; };
struct S2_23 { double m0; struct S1_23 m1; int m2; };
struct S3_23 { signed char m0; };
N unsigned char f4_23(double p0, struct S1_23 p1, struct S2_23 p2, long long p3, long long p4, double p5) {
  struct S2_23 l0 = p2;
  struct S2_23 *q0 = &l0;
  unsigned l1 = q0->m1.m3;
  struct S2_23 l2 = *q0;
  struct S2_23 *q2 = &l2;
  q0->m1.m2 = ((((l0.m2 & 0xffff) + (p2.m1.m3 & 0x3ff)) & 0xffff) | ((short)q0->m1.m3 & 0x3ff));
  return 131;
}
N signed char f5_23(struct S1_23 p0) {
  unsigned long long l0 = p0.m2;
  return 218;
}
N double f6_23(float p0, int p1, struct S2_23 p2, double p3, unsigned short p4, unsigned long long p5, struct S3_23 p6, unsigned p7) {
  unsigned short l0 = 85;
  p2 = (struct S2_23){.m0 = lim(p0 * p3), .m1 = (struct S1_23){.m0 = ((p2.m2 ? p3 : -1.625f) < (double)(p2.m1.m4 & 0x3fff)), .m1 = p0, .m2 = ((((p2.m1.m4 & 0xffff) ^ (p2.m1.m4 & 0x3ff)) & 0xffff) - (((p4 & 0xffff) ^ (-183 & 0x3ff)) & 0x3ff)), .m3 = (((74 ? p6.m0 : p4) & 0xffff) ^ (((-243 & 0xffff) * (l0 & 0x3ff)) & 0x3ff)), .m4 = (int)p0}, .m2 = ((p2.m1.m4 & 0xffff) - ((-270 == p7) & 0x3ff))};
  p2.m1.m3 ^= (signed char)(27 ? 91 : p2.m1.m2);
  p6 = (struct S3_23){.m0 = -148};
  p2 = (struct S2_23){.m0 = lim(lim(p3 + p0) * p2.m1.m1), .m1 = (struct S1_23){.m0 = (unsigned char)293, .m1 = ((p2.m1.m2 ? 43 : -174) ? (p2.m1.m4 ? p2.m1.m1 : 0.0) : p0), .m2 = (unsigned short)((256 & 0xffff) - (p2.m1.m0 & 0x3ff)), .m3 = p2.m2, .m4 = (p2.m1.m3 >= (p6.m0 == p1))}, .m2 = ((((p2.m1.m2 & 0xffff) * (p2.m2 & 0x3ff)) & 0xffff) | (p2.m1.m0 & 0x3ff))};
  if ((((p6.m0 != p5) & 0xffff) + (p6.m0 & 0x3ff))) {
    p6 = (struct S3_23){.m0 = p5}; } else {
    p4 = (((int)p3 & 0xffff) + (((l0 & 0xffff) | (-16 & 0x3ff)) & 0x3ff)); }
  return (double)(((p4 & 0xffff) - (144 & 0x3ff)) & 0x3fff);
}
N struct S3_23 f7_23(struct S1_23 p0, unsigned long long p1, unsigned char p2, unsigned char p3, double p4, double p5, long long p6, unsigned short p7) {
  unsigned char l0 = (((int)p4 & 0xffff) - ((int)p0.m1 & 0x3ff));
  double l1 = (double)lim(p0.m1 + p0.m1);
  p0 = p0;
  return (struct S3_23){.m0 = ((signed char)-23 ? p0.m3 : ((p0.m3 & 0xffff) ^ (l0 & 0x3ff)))};
}
N struct S3_23 f8_23(float p0, int p1, float p2, short p3, float p4, struct S3_23 p5, double p6, unsigned char p7) {
  struct S2_23 l0 = (struct S2_23){.m0 = lim(p6 + lim(0.0 * 8.125f)), .m1 = (struct S1_23){.m0 = ((((p5.m0 & 0xffff) - (p5.m0 & 0x3ff)) & 0xffff) ^ (p1 & 0x3ff)), .m1 = ((p4 != p0) ? lim(p2 + 3.0) : p6), .m2 = p3, .m3 = ((p1 & 0xffff) ^ ((short)p5.m0 & 0x3ff)), .m4 = ((((p1 & 0xff) >> 3) & 0xffff) - (-163 & 0x3ff))}, .m2 = (p4 != p4)};
  short l1 = ((l0.m1.m3 & 0xffff) - (l0.m1.m4 & 0x3ff));
  double l2 = (- lim(p4 + 2.0));
  if ((int)(double)l0.m1.m1) {
    l0.m1.m1 = f6_23(p0, ((((l0.m1.m2 & 0xff) % 4) & 0xff) % 3), l0, lim(lim(p0 - 6.0) + l0.m0), l0.m1.m0, -252, p5, (((p5.m0 & 0xffff) + (p3 & 0x3ff)) ? l0.m1.m2 : ((l1 & 0xffff) - (l0.m1.m0 & 0x3ff)))); } else {
    l0.m1.m2 |= ((((p7 & 0xffff) | (138 & 0x3ff)) & 0xff) >> 6); }
  p1 = ((((162 & 0xffff) ^ (l0.m1.m3 & 0x3ff)) & 0xff) / 8);
  p0 = lim(p0 + ((l0.m1.m2 ? l0.m1.m4 : l0.m1.m2) ? (double)l0.m1.m1 : 0.0));
  l0.m1.m4 &= ((((l0.m1.m2 & 0xffff) + (44 & 0x3ff)) & 0xff) / 2);
  return (struct S3_23){.m0 = l0.m1.m0};
}
static unsigned char (*t_f4_23)(double, struct S1_23, struct S2_23, long long, long long, double) = f4_23;
static signed char (*t_f5_23)(struct S1_23) = f5_23;
static double (*t_f6_23)(float, int, struct S2_23, double, unsigned short, unsigned long long, struct S3_23, unsigned) = f6_23;
static struct S3_23 (*t_f7_23)(struct S1_23, unsigned long long, unsigned char, unsigned char, double, double, long long, unsigned short) = f7_23;
static struct S3_23 (*t_f8_23)(float, int, float, short, float, struct S3_23, double, unsigned char) = f8_23;
static void run_23(void) {
  { struct S3_23 x = f7_23((struct S1_23){.m0 = (((-203 ? 4 : 4) & 0xff) / 7), .m1 = lim(lim(1.5 + 1.5) + (float)1.5), .m2 = (((4 ? 4 : 4) & 0xffff) - ((4 ? 4 : 4) & 0x3ff)), .m3 = 4, .m4 = (signed char)(unsigned char)-194}, (((4 ? 4 : 4) & 0xffff) | (4 & 0x3ff)), ((4 & 0xffff) | (((-54 & 0xff) >> 3) & 0x3ff)), ((1.5 > 1.5) != (unsigned short)-215), lim((double)(4 & 0x3fff) * 3.0), 1.5, ((4 & 0xffff) + ((4 == 293) & 0x3ff)), (((int)1.5 & 0xffff) * ((int)1.5 & 0x3ff))); printf("%lld\n", (long long)x.m0); }
  { struct S3_23 x = (*t_f7_23)((struct S1_23){.m0 = 132, .m1 = 3.0, .m2 = 11, .m3 = ((((-102 & 0xff) % 6) & 0xffff) | (((45 & 0xffff) ^ (11 & 0x3ff)) & 0x3ff)), .m4 = (int)7.625}, ((32 & 0xff) >> 3), 11, (((int)3.0 & 0xffff) ^ ((int)3.0 & 0x3ff)), 3.0, (double)(((11 & 0xffff) * (11 & 0x3ff)) & 0x3fff), ((int)11 < (11 ? 239 : 299)), (((int)3.0 & 0xff) << 1)); printf("%lld\n", (long long)x.m0); }
  { struct S3_23 x = f8_23((double)((int)5.0 & 0x3fff), ((85 ? -267 : -3) ? -3 : -3), lim((float)0.0 * lim(0.0 + 2.0)), (((-3 ? -3 : -3) & 0xffff) * ((unsigned short)-3 & 0x3ff)), 0.0, (struct S3_23){.m0 = (0.0 < lim(6.0 - 0.0))}, 8.0, (lim(0.0 - -2.250f) <= (double)0.0)); printf("%lld\n", (long long)x.m0); }
  { struct S3_23 x = f8_23((float)(((4 & 0xff) >> 5) & 0x3fff), 4, 1.5, ((4 & 0xffff) | (((4 & 0xffff) - (4 & 0x3ff)) & 0x3ff)), (- (float)1.5), (struct S3_23){.m0 = (1.5 > 4.0)}, lim(1.5 - (float)1.5), ((1.5 >= 1.5) >= ((4 & 0xff) % 4))); printf("%lld\n", (long long)x.m0); }
  { struct S3_23 x = (*t_f8_23)((double)lim(3.0 - 8.0), 11, (float)((11 ? 11 : 11) & 0x3fff), (int)lim(3.0 + 3.0), lim(lim(6.0 - 3.0) - (11 ? 3.0 : 5.000)), (struct S3_23){.m0 = 11}, lim(3.0 - 3.0), 11); printf("%lld\n", (long long)x.m0); }
}

int main(void) { return 0; }
