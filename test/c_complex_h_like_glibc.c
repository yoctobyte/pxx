/* <complex.h> over a grid of arguments */
#include <stdio.h>
#include <complex.h>
#include <math.h>
#include <float.h>
static double cl(double x, double m) { return fabs(x) < 1e-13 * m ? copysign(0.0, 1.0) : x == 0 ? 0 : x; }
static void p(const char *n, double complex z) { double m = cabs(z); if (!(m < INFINITY)) m = 0; if (m > 0 && m < 1) m = 1; printf("%s %.9g %.9g\n", n, cl(creal(z), m), cl(cimag(z), m)); }
#define F(n) p(#n, n(z)); { float complex q = n##f(z); if (cabsf(q) < 1e30f && cabsf(q) > 1e-6f) printf("%.4g %.4g\n", fabsf(crealf(q)) < 1e-5f ? 0 : crealf(q), fabsf(cimagf(q)) < 1e-5f ? 0 : cimagf(q)); }
int main(void) {
  static const double v[] = { 0, 1, -1, 0.5, -0.3, 2, -3.5, 1e-3, 20, 45 };
  for (int i = 0; i < 10; i++) for (int j = 0; j < 10; j++) {
    double complex z = v[i] + v[j] * I;
    printf("z %g %g: %.12g %.12g\n", creal(z), cimag(z), cabs(z), carg(z));
    F(csqrt) F(cexp) F(csin) F(ccos) F(csinh) F(ccosh) F(ctan) F(ctanh)
    if (z != 0) { F(clog) p("pow", cpow(z, 0.5 - 0.25 * I)); }
    F(casin) F(cacos) F(casinh) F(cacosh)
    if (cabs(z) != 1) { F(catan) F(catanh) }
    p("conj", conj(z)); p("proj", cproj(z));
  }
  p("big", csqrt(1e308 + 1e308 * I)); p("small", csqrt(4e-310) * 1e150); p("log", clog(1e300 - 1e300 * I)); p("asin", casin(1e200 + 1e200 * I)); p("acosh", cacosh(-1e200 + 1e200 * I));
  double complex c = CMPLX(1.5, -2); long double complex l = 3.0L + 4.0L * I; printf("%g %g %.3Lf %.3Lf %.3Lf\n", creal(c * c), cimag(c / I), cabsl(l), creall(csqrtl(l)), cimagl(conjl(l)));
  printf("%.6f %.6f\n", creal(cexp(I * M_PI)), cimag(cproj(INFINITY - 2 * I)) + signbit(cimag(cproj(INFINITY - 2 * I))));
  return 0;
}
