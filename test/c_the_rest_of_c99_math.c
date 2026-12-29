/* erf, tgamma, fma, remquo and the float and long double forms */
#include <stdio.h>
#include <math.h>
#define P(e) printf("%s = %.12g\n", #e, (double)(e))
int main(void) {
  int q; double (*f)(double) = erfc;
  P(erf(0.5)); P(erf(-3)); P(erfc(2)); P(f(10.5)); P(tgamma(5)); P(tgamma(4.5)); P(tgamma(-1.5)); P(lgamma(0.5)); P(lgamma(100)); P(lgamma(-2.5));
  P(fma(0.1, 10, -1)); P(fma(3, 1.0 / 3, -1)); P(fmaf(0.1f, 10, -1)); P(fdim(5, 3)); P(fdim(3, 5));
  P(ilogb(1000)); P(logb(0.1)); P(ilogb(0)); P(scalbln(1.5, 4)); P(nexttoward(1, 2)); P(nextafter(1, 2) - 1);
  P(remquo(-29, 3, &q)); P(q); P(remquo(7, 2, &q)); P(q);
  P(cbrtf(27)); P(hypotf(3, 4)); P(sinhf(1)); P(atanhf(0.5f)); P(exp2f(3)); P(expm1f(1e-5f)); P(log1pf(1e-5f)); P(log10f(1000));
  P(rintf(2.5f)); P(lrintf(3.5f)); P(llroundf(-2.5f)); P(copysignf(3, -0.0f)); P(remainderf(5, 3)); P(frexpf(10, &q)); P(q); P(ldexpf(0.5f, 5)); P(scalbnf(3, 2));
  P(sinhl(1)); P(hypotl(5, 12)); P(fmaxl(1, 2)); P(tgammal(6)); P(cbrtl(8));
  P(fmax(1, NAN)); P(fmax(NAN, 1)); P(fmin(1, NAN)); P(fminf(NAN, 2));
  return 0;
}
