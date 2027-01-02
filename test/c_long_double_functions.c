/* bug-c-long-double-math-went-through-double: expl (10000.5L) was inf, and
   fmaxl, rintl ... lost the bits a double has not. Output is glibc's. */
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
volatile long double a = 1.0L + 0x1p-63L, b = 1.0L, big = 0x1p12000L, sm = 0x1p-12000L, h = 2.5L, n = -3.75L, t = 0x1p62L + 0.5L, o = 0x1p63L + 1.0L;
#define P(e) printf("%-22s %La %.19Lg\n", #e, (long double)(e), (long double)(e))
int main(void) { int q = 0, e; long double ip;
 P(fmaxl(a, b)); P(fminl(big, big * 2)); P(fdiml(a, b)); P(hypotl(big, big)); P(hypotl(3, 4)); P(rintl(h)); P(rintl(t)); P(rintl(big)); P(nearbyintl(n)); P(roundl(t)); P(floorl(t)); P(ceill(t)); P(truncl(-t)); P(logbl(big)); P(ilogbl(big)); P(ilogbl(sm)); P(scalbnl(a, 1000)); P(scalbnl(a, -16400)); P(scalblnl(a, 5000)); P(fmal(a, a, -1)); P(fmal(big, big, 1)); P(remainderl(o, 3)); P(remquol(o, 7, &q)); P(q); P(fmodl(o, 1000)); P(fmodl(big, 7)); P(cbrtl(big)); P(cbrtl(27)); P(sqrtl(big)); P(sqrtl(2)); P(fabsl(-a)); P(copysignl(a, -1)); P(nextafterl(1, 2)); P(frexpl(big, &e)); P(e); P(modfl(-t, &ip)); P(ip); P(ldexpl(a, 3000)); P(lrintl(o / 4)); P(llroundl(t)); P(lroundl(n)); P(nextafterl(big, 0)); P(nanl("") != 0); P(strtold("1e4000", 0)); P(strtold("1.1", 0)); P(atan2l(big, big)); return 0; }
