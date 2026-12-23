/* Complex arithmetic lowered to its parts, imaginary constants (complex.h's
   I is (__extension__ 1.0iF)), and conversions between complex types on a
   cast, an assignment and a return (mpc's get_x.c: I * x + y returned as
   double and long double complex). feature-c-complex-conversions,
   feature-c-imaginary-constants. The parts are read through a pointer: a
   complex type has the layout of an array of two of its real type (C11
   6.2.5p13). */
#include <stdio.h>
#define RE(z) (((double *) &(z))[0])
#define IM(z) (((double *) &(z))[1])
static double _Complex mk (double re, double im) { return 1.0iF * im + re; }
static long double _Complex wide (double re, double im) { return 1.0iF * im + re; }
int main (void) {
  double _Complex a = mk (1.0, 2.0), b = mk (3.0, -4.0);
  double _Complex s = a + b, d = a - b, p = a * b, q = a / b;
  float _Complex f = 2.0f + 1.0iF;
  long double _Complex w = wide (5.0, 6.0);
  double _Complex r = a * 2.0, t = 3.0 - a, u = a / 2.0, h;
  printf ("%g %g | %g %g | %g %g | %.6f %.6f\n", RE (s), IM (s), RE (d), IM (d), RE (p), IM (p), RE (q), IM (q));
  printf ("%g %g | %Lg %Lg\n", (double) ((float *) &f)[0], (double) ((float *) &f)[1],
          ((long double *) &w)[0], ((long double *) &w)[1]);
  printf ("%g %g | %g %g | %g %g\n", RE (r), IM (r), RE (t), IM (t), RE (u), IM (u));
  printf ("%d %d %d\n", a == a, a == b, a != b);
  a = 7.0; b = (double _Complex) f; h = 2.0i;
  printf ("%g %g | %g %g | %g %g\n", RE (a), IM (a), RE (b), IM (b), RE (h), IM (h));
  return 0;
}
