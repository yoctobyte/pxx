#include <stdio.h>
#include <math.h>
#include <float.h>
#define I 1.0iF
double a = INFINITY, b = -INFINITY, c = NAN; double t[] = { INFINITY, -INFINITY, HUGE_VAL, NAN, 1 }; float tf[2] = { INFINITY, -HUGE_VALF }; float s = INFINITY;
struct { double d; float f; } r = { INFINITY, -INFINITY }; struct { double m[2]; } rm[2] = { { { INFINITY, 1 } }, { { -HUGE_VAL, DBL_MAX } } }; double t2[2][2] = { { INFINITY, 2 }, { 3, NAN } };
double e[] = { __builtin_inf () * 0 + 1, __builtin_huge_val (), __builtin_nanf (""), __builtin_fabs (-2.5), __builtin_inff () > 1 ? 4 : 5 };
double _Complex z1 = 1.0, z2 = 2, z3 = I, z4 = 1.5 + 2.5 * I, zt[3] = { 1, 2.0 * I, 3 - I }; float _Complex zf = 1.5f; double _Complex zz; static double _Complex zs = -4.0; struct { int k; double _Complex z; } zr = { 1, 2.0 + 3.0 * I };
#define P(z) printf ("(%g %g) ", (double) __real__ (z), (double) __imag__ (z))
int main (void) { int i;
  static double la[] = { INFINITY, -NAN }; double lb[] = { INFINITY, -INFINITY }; static double _Complex lz = 7.0;
  printf ("%g %g %d\n", a, b, c != c); for (i = 0; i < 5; i++) printf ("%g ", fabs (t[i])); printf ("%d %g %g %g\n", signbit (t[1]) != 0, tf[0], tf[1], s);
  printf ("%g %g %g %g %g %g %g %d\n", r.d, r.f, rm[0].m[0], rm[1].m[0], rm[0].m[1], t2[0][0], t2[1][0], t2[1][1] != t2[1][1]); for (i = 0; i < 5; i++) printf ("%g ", fabs (e[i]));
  printf ("\n%g %d %g %g\n", la[0], la[1] != la[1], lb[0], lb[1]); P (z1); P (z2); P (z3); P (z4); for (i = 0; i < 3; i++) P (zt[i]); P (zf); P (zz); P (zs); P (zr.z); P (lz); printf ("\n");  { double _Complex q = 1; __real__ q = 5; __imag__ q += 2; P (q); P (q * 2 + 1); P (-q); printf ("%g %g %d ", __real__ 3.5, __imag__ 3.5, (int) sizeof (__real__ zf)); } { static double dz[] = { 1.0 / 0.0, -1.0 / 0.0, 0.0 / 0.0, (float) 0.1, 1.0 / 3 }; double x = (float) 0.1; printf ("%g %g %d %.17g %.17g %.17g\n", dz[0], dz[1], dz[2] != dz[2], dz[3], x, dz[4]); } return 0; }
