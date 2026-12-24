#include <stdio.h>
static int g1(unsigned char x) { return x; }
static int g2(signed char x) { return x + 1; }
static long g3(unsigned x) { return x; }
static unsigned char f1(int x) { return x; }
static short f2(long x) { return x; }
static unsigned f3(int x) { return x; }
static int f4(unsigned x) { return x; }
static _Bool f5(int x) { return x; }
static int g5(_Bool x) { return x; }
static float f6(double x) { return x; }
static double g6(float x) { return x; }
static int f7(double x) { return x; }
static unsigned char f8(int c, int x) { if (c) return x; else return x + 1; }
static char f9(int c) { return c; }
static int ga(char c) { return c; }
int main(void) { int i = 300, m = -1; long l = 5000000001L; double d = 0.1; unsigned u = 4000000000u;
printf("%d %d %d %ld %ld\n", g1(i), g1(m), g2(i), g3(m), g3(l));
printf("%d %d %u %d %d %d\n", f1(i), f2(l), f3(m), f4(u), f5(i), g5(i));
printf("%.10f %.10f %d %d %d %d %d\n", f6(d), g6(d), f7(-2.9), f8(1, i), f8(0, i), f9(200), ga(i));
printf("%d %d %d %d\n", g1(300), f1(300) == 44, (long)f3(m) > 0, g1(l) + f1(m));
return 0; }
