#include <stdio.h>
#include <math.h>
float g = 2.5f, h[] = { 0.1f, -3.f };
int main (void)
{
  float a = 2.5f; double c = 2.5f, e = 0.1f; float n = NAN, i = INFINITY;
  printf ("%d %d %d %d\n", a == 2.5, c == 2.5, e == 0.1, (int) (a * 100.f));
  printf ("%d %d %d %d %d\n", n != n, i > 1e30f, g == 2.5, (int) (h[0] * 1000.f), (int) h[1]);
  return 0;
}
