#include <stdio.h>
int main (void) {
  double _Complex z = (double _Complex) 1.5;
  float _Complex f = (float _Complex) 3;
  double _Complex w = (double _Complex) (2 + 1);
  long double _Complex l = (long double _Complex) 2.25L;
  double *zp = (double *) &z, *wp = (double *) &w; float *fp = (float *) &f; long double *lp = (long double *) &l;
  printf ("%g %g %g %g %g %g %Lg %Lg %d\n", zp[0], zp[1], (double) fp[0], (double) fp[1], wp[0], wp[1], lp[0], lp[1], (int) sizeof ((double _Complex) 1));
  return 0;
}
