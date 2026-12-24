/* A declared float parameter past the eighth FP argument travels on the
   stack, as a single in the low four bytes of its slot (AAPCS64). pxx's
   aarch64 caller stored the double bits there, and 9.5f arrived as 0 (the
   low half of the double 9.5). Directly and through a pointer. */
#include <stdio.h>
typedef double (*fn) (double, float, double, float, double, float, double, float, float, double, int);
static double f9 (double a, float b, double c, float d, double e, float f, double g, float h, float i, double j, int k) {
  double z = i; return z * 10 + j * 100 + k + a + b + c + d + e + f + g + h;
}
static double f9b (double a, float b, double c, float d, double e, float f, double g, float h, float i, double j, int k) {
  return i * 10 + j * 100 + k + h;
}
static float many (float a, float b, float c, float d, float e, float f, float g, float h, float i, float j, float k) {
  return a + b + c + d + e + f + g + h + i * 100 + j * 1000 + k * 10000;
}
int main (void) {
  fn p = f9b;
  printf ("%g %g\n", f9 (1, 2, 3, 4, 5, 6, 7, 8, 9.5f, 10.25, 11), p (1, 2, 3, 4, 5, 6, 7, 8, 9.5f, 10.25, 11));
  printf ("%g\n", many (1, 2, 3, 4, 5, 6, 7, 8, 0.5f, 0.25f, 0.125f));
  return 0;
}
