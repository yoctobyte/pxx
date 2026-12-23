/* _Float32, _Float64, _Float32x and _Float64x are float, double, double and
   long double when the compiler claims __GNUC__ >= 7 (glibc's headers use
   them then: stdlib.h's strtof32). feature-c-floatn-type-names */
#include <stdio.h>
int main (void) {
  _Float32 a = 1.5f; _Float64 b = 2.25; _Float32x c = 3.0; _Float64x d = 4.5L;
  printf ("%d %d %d %d\n", (int) sizeof a, (int) sizeof b, (int) sizeof c, (int) sizeof d);
  printf ("%g %g %g %Lg\n", (double) a, (double) b, (double) c, (long double) d);
  printf ("%g\n", (double) (a * b + c));
  return 0;
}
