/* arguments for _Bool, _Complex, and integer parameters, called directly and through pointers */
#include <stdio.h>
#include <stdbool.h>
#include <complex.h>
static float complex id(float complex z) { return z; }
static double complex idd(double complex z) { return z; }
static int bo(bool b) { return b; }
static int in(int i) { return i; }
static unsigned long long low(unsigned long long u) { return u; }
struct ops { int (*b)(bool); int (*i)(int); double complex (*z)(double complex); };
static int (*pick(void))(bool) { return bo; }
static void pc(double complex d) { printf("%g %g\n", creal(d), cimag(d)); }
int main(void) {
  struct ops o = { bo, in, idd }; int (*fb)(bool) = bo; float complex (*ff)(float complex) = id; unsigned long long (*fl)(unsigned long long) = low;
  pc(id(2)); pc(id(CMPLX(3, 4))); pc(idd(2.5f)); pc(idd(CMPLXF(1, 2))); pc(ff(7)); pc(ff(CMPLX(8, 9))); pc(o.z(CMPLXF(5, 6))); pc(o.z(-1)); pc(3); pc(cexp(0)); pc(csqrtf(CMPLX(-4, 0)));
  printf("%d %d %d %d %d %d\n", bo(256), fb(256), o.b(512), pick()(1024), (*fb)(0.5), fb(0));
  printf("%d %d %d\n", in(2.9), o.i(-3.9), (&o)->i(4.5f));
  printf("%llx %llx\n", low(-1), fl(1e10));
  return 0;
}
