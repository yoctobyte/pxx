#include <stdio.h>
double t[3] = { 83.91f * 7022532662825156837ULL, 1.1f * 16777217, 16777217 + 0.5f };
int main (void) {
  float e = 83.91f; unsigned long long u = 7022532662825156837ULL; int i = 16777217; float o = 1.1f;
  double a = e * u, b = o * i, c = i + 0.5f, d = e * o, x = e - u;
  printf ("%d %d %d\n", (int) sizeof (e * u), (int) sizeof (e * i), (int) sizeof (e * 1.0));
  printf ("%.17g %.17g %.17g %.17g %.17g\n", a, b, c, d, x);
  printf ("%.17g %.17g %.17g\n", t[0], t[1], t[2]);
  printf ("%d %d\n", i == (float) i, e * u == (double) e * u);
  return 0;
}
