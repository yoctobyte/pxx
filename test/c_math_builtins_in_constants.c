/* ... and in floating initialisers. */
#include <stdio.h>
double a[] = { __builtin_sqrt (4.0), __builtin_sqrt (2.0), 2 * __builtin_sqrt (2.0), __builtin_fabs (-3.5), __builtin_floor (-2.5), __builtin_ceil (2.1), __builtin_trunc (-2.9), __builtin_round (2.5), __builtin_copysign (3.0, -1.0), __builtin_fmax (1.0, 2.0), __builtin_fmin (1.0, 2.0), __builtin_floor (-0.5), 7 };
float f[] = { __builtin_sqrtf (2.0f), __builtin_fabsf (-1.5f), __builtin_floorf (1.5f), __builtin_sqrtf (3) * 2 };
long double l[] = { 1, __builtin_fabsl (-0.5L), 2 };
static const double s = -__builtin_sqrt (0.5) + 1;
int k = __builtin_sqrt (17.0);
int main (void) { static double loc = __builtin_sqrt (3.0);
for (int i = 0; i < 13; i++) printf ("%a ", a[i]); for (int i = 0; i < 4; i++) printf ("%a ", f[i]); for (int i = 0; i < 3; i++) printf ("%La ", l[i]); printf ("%a %d %a\n", s, k, loc); return 0; }
