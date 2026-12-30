/* The x86-64 calling convention, checked without a second compiler: each
   function is called through a type that the psABI passes the same way.
   bug-c-a-float-argument-on-the-stack-travels-as-a-double,
   bug-c-a-packed-struct-with-an-unaligned-field-travels-in-registers */
#include <stdio.h>
struct F2 { float a, b; };                                  /* one eightbyte: a float is its low half */
struct __attribute__((packed)) P { char c; double d; };     /* class MEMORY: takes no register */
static float f(double a, double b, double c, double d, double e, double g, double h, double i, float x, float y) { return x * 100 + y; }
static float s(double a, double b, double c, double d, double e, double g, double h, double i, struct F2 x, struct F2 y) { return x.a * 100 + y.a; }
static double pf(struct P p, long a, double z) { return p.c * 1000 + p.d + a * 10 + z; }
static struct P pr(long a) { struct P p = {(char)a, a + 0.5}; return p; }
static long prh(struct P *r, long a) { r->c = (char)a; r->d = a + 0.25; return (long)r; }
typedef float (*FF)(double, double, double, double, double, double, double, double, float, float);
typedef float (*FS)(double, double, double, double, double, double, double, double, struct F2, struct F2);
int main(void) {
  struct F2 x = {9.5f, 0}, y = {10.5f, 0}; struct P p = {3, 4.5}; struct P r;
  void *volatile vf = (void *)f, *volatile vs = (void *)s, *volatile vp = (void *)pf, *volatile vh = (void *)prh, *volatile vr = (void *)pr;
  printf("%g %g\n", f(1, 2, 3, 4, 5, 6, 7, 8, 9.5f, 10.5f), ((FF)vf)(1, 2, 3, 4, 5, 6, 7, 8, 9.5f, 10.5f));
  printf("%g %g\n", ((FS)vf)(1, 2, 3, 4, 5, 6, 7, 8, x, y), ((FF)vs)(1, 2, 3, 4, 5, 6, 7, 8, 9.5f, 10.5f));
  printf("%g %g %g\n", pf(p, 7, 0.25), ((double (*)(long, struct P, double))vp)(7, p, 0.25), ((double (*)(double, long, struct P))vp)(0.25, 7, p));
  r = ((struct P (*)(long))vh)(5); printf("%d %g\n", r.c, r.d);
  printf("%d\n", (int)(((long (*)(struct P *, long))vr)(&r, 6) == (long)&r)); printf("%d %g\n", r.c, r.d);
  return 0;
}
