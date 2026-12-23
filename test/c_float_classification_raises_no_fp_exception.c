/* isfinite, isinf, fpclassify, isnormal and __builtin_isinf_sign raise no
   floating-point exception, as gcc's do: they computed x - x, and an
   infinity raised FE_INVALID (fmt format-test float_test.isnan) */
#include <stdio.h>
#include <fenv.h>
#include <math.h>
#include <float.h>
int main (void) { volatile double v[7] = { INFINITY, -INFINITY, NAN, 1.0, DBL_MAX, -DBL_MAX, 1e-310 }; volatile float w[4] = { INFINITY, NAN, FLT_MAX, 1e-40f };
 for (int i = 0; i < 7; i++) { feclearexcept (FE_ALL_EXCEPT); int a = isfinite (v[i]), b = isinf (v[i]) != 0, c = fpclassify (v[i]), d = isnormal (v[i]), e = __builtin_isinf_sign (v[i]); printf ("%d %d %d %d %d fe=%d\n", a, b, c, d, e, fetestexcept (FE_ALL_EXCEPT)); }
 for (int i = 0; i < 4; i++) { feclearexcept (FE_ALL_EXCEPT); int a = isfinite (w[i]), b = isinf (w[i]), c = fpclassify (w[i]), d = isnormal (w[i]); printf ("f %d %d %d %d fe=%d\n", a, b, c, d, fetestexcept (FE_ALL_EXCEPT)); } return 0; }
